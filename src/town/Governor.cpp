#include "town/Governor.h"

#include <stdlib.h>
#include <string.h>

#include "audio/GameAudio.h"
#include "audio/TownSounds.h"
#include "core/Angles.h"
#include "core/TextFormat.h"
#include "core/TextWrap.h"
#include "dance/Dance.h"
#include "duel/Duel.h"
#include "game/Challenge.h"
#include "game/CrewAllocation.h"
#include "game/EventLog.h"
#include "game/GameGlobals.h"
#include "game/GameState.h"
#include "game/CityQueries.h"
#include "game/ShipSpawn.h"
#include "input/Input.h"
#include "quest/DeliveryMissions.h"
#include "quest/Missions.h"
#include "quest/TreasureMaps.h"
#include "render/SceneLighting.h"
#include "render/SceneModel.h"
#include "render/Sky.h"
#include "sailing/MoveShip.h"
#include "sailing/ShipNavigation.h"
#include "scene/PlunderScene.h"
#include "scene/TownInterior.h"
#include "scene/WeddingAndLostCity.h"
#include "terrain/LandscapeConfig.h"
#include "town/TownMenu.h"
#include "town/Tavern.h"
#include "town/TownGossip.h"
#include "town/TownUtf8Chain.h"
#include "town/TavernUtf8Chain.h"
#include "town/TownLeaders.h"
#include "ui/MapScreen.h"
#include "ui/MessageBox.h"

static int SelectGovernorPleasedEventIndexes(int nation, int* selectedIndexes, int maxAccepted);
static int SelectGovernorOffendedEventIndexes(int nation, int* selectedIndexes, int maxAccepted);
static void SetGovernorEventSummaryLeadIn(TavernUtf8Chain* text, const char* format, int failurePoint);
static void AppendGovernorEventSummaryText(TavernUtf8Chain* text, const char* format);
static void AppendGovernorEventSummaryRank(TavernUtf8Chain* text, const char* format, int rankIndex);
static void DescribeGovernorEventSummaryEvent(int eventIndex, TavernUtf8Chain* text,
                                               int failurePoint, int selectedIndex);
static void AppendGovernorEventSummaryRaw(TavernUtf8Chain* text, const char* literal);
static void AppendGovernorEventSummarySuffix(TavernUtf8Chain* text, const char* format);

// The governor's animations (PlayTownSceneAnimation), named after their sequences in the governor's .kfm.
enum eGovernorAnimation {
    GOVERNOR_ANIM_GREETING = 1000,
    GOVERNOR_ANIM_RESCUED = 1005,         // his daughter brought back
    GOVERNOR_ANIM_LETTER = 1010,          // a letter of marque
    GOVERNOR_ANIM_WAR = 1020,             // the nation's wars and treaties
    GOVERNOR_ANIM_MAP = 1030,
    GOVERNOR_ANIM_PLUCK_PRIZES = 1040,    // a ship to prey on; also the fencing master's offer
    GOVERNOR_ANIM_CONGRATS = 1060,
    GOVERNOR_ANIM_PROMOTE = 1070,         // a promotion above a letter of marque
    GOVERNOR_ANIM_RESCUE_PLEA = 1080,
    GOVERNOR_ANIM_RESCUE_ACCEPT = 1086,
    GOVERNOR_ANIM_RESCUE_DECLINE = 1088,
    GOVERNOR_ANIM_AT_PEACE = 1090,        // played for a price named and for an estate granted
    GOVERNOR_ANIM_EXIT_DAUGHTER = 1478,   // the player leaves, the daughter in the room
    GOVERNOR_ANIM_EXIT = 1498,
};

// How the visit ends: no farewell (the daughter or a closing animation has ended the scene), the governor's with
// the daughter not come in, or with her in the room.
enum eGovernorFarewell {
    GOVERNOR_FAREWELL_NONE = -1,
    GOVERNOR_FAREWELL_ALONE = 0,
    GOVERNOR_FAREWELL_DAUGHTER = 1,
};

// The options of the visit's questions, as the box returns them.
enum eLetterChoice {
    LETTER_CHOICE_PAY = 0,       // "That seems reasonable."
    LETTER_CHOICE_PASS = 1,      // "I'll pass."
};
enum eFencingChoice {
    FENCING_CHOICE_SCRATCH = 0,  // "No, it is but a scratch."
    FENCING_CHOICE_PRACTICE = 1,
};
enum eBallChoice {
    BALL_CHOICE_ACCEPT = 0,
    BALL_CHOICE_RETREAT = 1,     // "Beat a hasty retreat."
};
enum eJewelryChoice {
    JEWELRY_CHOICE_GIVE = 0,     // "I just happen to have ..." (or "I hope that I shall" without one)
};
enum eSuitorChoice {
    SUITOR_CHOICE_FIGHT = 0,     // "Have no fear madam, I will deal with him quickly."
};
enum eRescueChoice {
    RESCUE_CHOICE_DECLINE = 0,   // "That's a real shame." (CreateMendozaQuest's options)
    RESCUE_CHOICE_ACCEPT = 1,
};
enum eProposalChoice {
    PROPOSAL_CHOICE_ASK = 0,     // "Sir, I ask for your daughter's hand in marriage."
};
enum eEscortChoice {
    ESCORT_CHOICE_ESCORT = 0,    // "I will escort it personally."
};

// The level of her gift after a dance, by the dance's score: at least this much for each level (more than this for
// level 1).
enum {
    DANCE_GIFT_SCORE_LEVEL1 = 50,
    DANCE_GIFT_SCORE_LEVEL2 = 100,
    DANCE_GIFT_SCORE_LEVEL3 = 150,
    DANCE_GIFT_SCORE_LEVEL4 = 250,
    DANCE_GIFT_SCORE_LEVEL5 = 500,
};

static const float s_governorBoxAnchor = -0.5f;
static const int s_governorWaitTimeout = 9999;
static const int s_governorWeddingTimeout = 99999;
static const int s_governorDaughterTop = 8;
// The log events the governor looks back over for the player's deeds (pleasing, then offending), at most two told.
static const int s_governorPleasedEvents = 15;
static const int s_governorOffendedEvents = 16;
static const int s_governorMaxEventsTold = 2;

enum eGovernorEventSummaryTestFailure {
    GOV_SUMMARY_FAIL_NONE = 0,
    GOV_SUMMARY_C03_FIRST = 1,
    GOV_SUMMARY_C03_MIDDLE = 2,
    GOV_SUMMARY_C03_LAST = 3,
    GOV_SUMMARY_C04_FIRST = 4,
    GOV_SUMMARY_C04_MIDDLE = 5,
    GOV_SUMMARY_C04_LAST = 6,
};
// A letter of marque costs 250 gold, doubled for each other nation's commission the player holds, less 250 for
// each point of favor, at most 5000; with disfavor, 1000 for each point to be forgiven. Free on the easiest level.
static const int s_governorLetterBaseCost = 250;
static const int s_governorLetterCostPerFavor = 250;
static const int s_governorLetterMaxCost = 5000;
static const int s_governorPardonCostPerDisfavor = 1000;
static const int s_governorFavorForLetter = 3;  // the letter is given unasked
#ifdef PIRATES_MODERN
static const char s_governorLetterBaseText[] =
    "I am pleased to offer a Letter of Marque which authorizes you to plunder and sink the ships "
    "of our enemies!";
static const char s_governorLetterPardonText[] =
    " A discreet payment of @NUM gold pieces will allow us to forgive your previous "
    "offenses against the @NATIONALITY crown.\n 'That seems reasonable.'\n 'I'll pass.'\n";
static const char s_governorLetterPurchaseText[] =
    " The cost of this valuable document is a mere @NUM gold pieces.\n 'That seems "
    "reasonable.'\n 'I'll pass.'";

static void BuildLetterOfMarqueText(TownUtf8Chain& text, short favor, int* cost, int nation) {
    text.SetLiteral(s_governorLetterBaseText,
                    [] { g_textFormatter.SetText(s_governorLetterBaseText); });
    if (favor < 0) {
        *cost = favor * -s_governorPardonCostPerDisfavor;
        const int pardonCost = *cost;
        text.AppendTokens(s_governorLetterPardonText,
                          {TownUtf8Chain::Argument::Number(pardonCost),
                           TownUtf8Chain::Argument::ListIndex(static_cast<std::size_t>(nation))},
                          [pardonCost, nation] {
                              g_textFormatter.AppendText(s_governorLetterPardonText, pardonCost, nation);
                          });
    } else {
        *cost -= favor * s_governorLetterCostPerFavor;
        if (*cost < 0) {
            *cost = 0;
        } else if (*cost > s_governorLetterMaxCost) {
            *cost = s_governorLetterMaxCost;
        }
        if (*cost != 0) {
            const int purchaseCost = *cost;
            text.AppendTokens(s_governorLetterPurchaseText,
                              {TownUtf8Chain::Argument::Number(purchaseCost)},
                              [purchaseCost] {
                                  g_textFormatter.AppendText(s_governorLetterPurchaseText, purchaseCost);
                              });
        }
        // This was an explicit raw buffer append in the legacy chain, even at zero cost.
        text.AppendLiteral("\n", [] { strcat(g_strBuffer, "\n"); });
    }
}
#ifdef PIRATES_GOVERNOR_LETTER_TESTING
int GovernorTestFormatLetterOfMarque(int initialCost, short favor, int nation, bool* utf8Published,
                                         bool forceUtf8Failure) {
    int cost = initialCost;
    TownUtf8Chain text;
    const char savedTokenPrefix = g_textFormatter.m_tokenPrefix;
    if (forceUtf8Failure) {
        g_textFormatter.m_tokenPrefix = 'I';
    }
    BuildLetterOfMarqueText(text, favor, &cost, nation);
    g_textFormatter.m_tokenPrefix = savedTokenPrefix;
    const bool published = text.Publish();
    WordWrap(48, 0);
    if (utf8Published != nullptr) {
        *utf8Published = published;
    }
    return cost;
}
#endif
#endif
static const int s_governorAcresPerFavor = 50;
// Above these the governor's hopes for the player's promotion are less vague (standing is negative until then).
static const int s_promotionSomedayBelow = -5;
static const int s_promotionWellOnWayBelow = -2;
static const int s_governorMapReach = 250;
static const int s_governorShortDistance = 30;
static const int s_governorMapWaitMs = 500;
static const int s_governorBlockadeMinDistance = 8;
static const int s_governorShipClasses = 9;  // the ship types are three tiers of nine classes
static const int s_governorShipTiers = 3;
static const int s_governorBrigManeuverability = 2;
static const int s_governorTraderManeuverability = 1;
static const int s_governorTraderCargo = 10;
static const int s_governorTraderGold = 500;
static const int s_governorTraderGoldSpread = 100;
static const int s_governorTraderHeadStart = 150;  // MoveShip calls
// g_tavernHighlightMask's bit that sets the study's props (the butler) going.
static const int s_governorHighlightProps = 0x1000;
static const int s_governorDeliveryReach = 154;
// The landscape manager's streaming interval: set to it, the landscape streams at its next update.
static const unsigned int s_governorLandscapeStreamingInterval = 10;
// The duels in the garden: the player's fighting level, the fencing master's, and the fiance's before her beauty.
static const int s_governorDuelPlayerLevel = 4;
static const int s_fencingMasterLevel = 2;
static const int s_fianceBaseLevel = 3;
static const int s_governorDuelNoCrew = -1;           // Duel: no crews fighting around the duel
static const int s_governorDuelNoPirateCaptain = -1;
// SetMessagePicture's nation for a picture without a flag.
static const int s_governorPictureNoFlag = 4;
static const float s_governorMusicFade = 2.0f;
static const float s_governorFirstWeddingFade = 1.0f;
static const float s_governorWeddingFade = 8.0f;
static const int s_daughterRescueDanceScore = 500;
static const int s_daughterJewelryDanceScore = 250;
static const int s_daughterGiftScorePerLevel = 100;
static const int s_daughterMinGift = 1;
static const int s_daughterMaxGift = 5;
static const int s_daughterMaxLostCityMaps = 4;
// The stylish hat that makes up for too low a rank for the ball: at least this level, at most her beauty.
static const int s_daughterHatLevelMin = 1;
static const int s_daughterHatLevelMax = 2;

// In the English languages the lists run on in a sentence; the others put each item on a line.
static __forceinline bool GovernorListsRunOn()
{
    return g_textFormatter.m_language >= LANGUAGE_ENGLISH_US && g_textFormatter.m_language <= LANGUAGE_ENGLISH_LAST;
}

// The player's rank with the nation, as the governor reads it (a byte of the 16-bit entry).
static __forceinline unsigned char RankWith(int nation)
{
    return (unsigned char)g_player.promotions[nation];
}

#ifdef PIRATES_MODERN
// Token-specific list domains from localization/ru/text.ini: NATIONALITY has eight
// entries; RANK and RANKBONUS each have ten. Validate signed indexes before
// converting them to the typed unsigned ListIndex representation.
static TownUtf8Chain::Argument GovernorNationalityArgument(int index)
{
    if (index < 0 || index >= 8) {
        return {};
    }
    return TownUtf8Chain::Argument::ListIndex(static_cast<std::size_t>(index));
}

static TownUtf8Chain::Argument GovernorDirectionArgument(int index)
{
    if (index < 0 || index >= 8) {
        return {};
    }
    return TownUtf8Chain::Argument::ListIndex(static_cast<std::size_t>(index));
}

static TownUtf8Chain::Argument GovernorRankArgument(int index)
{
    if (index < R_None || index > R_Duke) {
        return {};
    }
    return TownUtf8Chain::Argument::ListIndex(static_cast<std::size_t>(index));
}

static TownUtf8Chain::Argument GovernorRankBonusArgument(int index)
{
    if (index < R_None || index > R_Duke) {
        return {};
    }
    return TownUtf8Chain::Argument::ListIndex(static_cast<std::size_t>(index));
}

static const char s_governorPromotionAnnouncement[] =
    "In recognition of your service to the @NATIONALITY crown, I am pleased to promote you "
    "to the rank of @RANK, Congratulations! ";
static const char s_governorPromotionRankBonus[] =
    "(@RANKBONUS in @NATIONALITY ports)\n";

#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
// Test-only fault injection changes an argument kind, not the legacy replay inputs.
static int s_governorPromotionTestFailure = 0;
#endif

static void SetGovernorPromotionAnnouncement(TownUtf8Chain& text, bool useUtf8,
                                             int nationalityIndex, int rankIndex)
{
    if (!useUtf8) {
        g_textFormatter.SetText(s_governorPromotionAnnouncement, nationalityIndex, rankIndex);
        return;
    }

    TownUtf8Chain::Argument nationality = GovernorNationalityArgument(nationalityIndex);
    const TownUtf8Chain::Argument rank = GovernorRankArgument(rankIndex);
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
    if (s_governorPromotionTestFailure == 1) {
        nationality = TownUtf8Chain::Argument::Number(nationalityIndex);
    }
#endif
    text.SetTokens(s_governorPromotionAnnouncement, {nationality, rank},
                   [nationalityIndex, rankIndex] {
                       g_textFormatter.SetText(s_governorPromotionAnnouncement,
                                               nationalityIndex, rankIndex);
                   });
}

static void AppendGovernorPromotionRankBonus(TownUtf8Chain& text, bool useUtf8,
                                             int rankBonusIndex, int nationalityIndex)
{
    if (!useUtf8) {
        g_textFormatter.AppendText(s_governorPromotionRankBonus, rankBonusIndex, nationalityIndex);
        return;
    }

    TownUtf8Chain::Argument rankBonus = GovernorRankBonusArgument(rankBonusIndex);
    const TownUtf8Chain::Argument nationality = GovernorNationalityArgument(nationalityIndex);
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
    if (s_governorPromotionTestFailure == 2) {
        rankBonus = TownUtf8Chain::Argument::Number(rankBonusIndex);
    }
#endif
    text.AppendTokens(s_governorPromotionRankBonus, {rankBonus, nationality},
                      [rankBonusIndex, nationalityIndex] {
                          g_textFormatter.AppendText(s_governorPromotionRankBonus,
                                                     rankBonusIndex, nationalityIndex);
                      });
}

#endif

// Governor fencing-master offer, C07 (O42-O43). Keep these as two distinct source operations:
// both literals are independently translated by the Russian catalogue in their original order.
static const char s_governorFencingMasterInvitation[] =
    "I see by the scar on your cheek that you have been wounded in battle. Perhaps a brief "
    "session with my fencing master will sharpen your skills.";
static const char s_governorFencingMasterChoices[] =
    "\n No, it is but a scratch.\n Well, practice makes perfect.\n";

#ifdef PIRATES_MODERN
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
static int s_governorFencingMasterTestFailure = 0;
static int s_governorFencingMasterTestChoice = 0;
#endif

static void SetGovernorFencingMasterInvitation(TownUtf8Chain& text, bool useUtf8)
{
    if (!useUtf8) {
        g_textFormatter.SetText(s_governorFencingMasterInvitation);
        return;
    }

    const char* source = s_governorFencingMasterInvitation;
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
    if (s_governorFencingMasterTestFailure == 1) {
        source = "\xC0"; // Deliberately invalid UTF-8; the replay callback still uses the original O42 literal.
    }
#endif
    text.SetLiteral(source, [] {
        g_textFormatter.SetText(s_governorFencingMasterInvitation);
    });
}

static void AppendGovernorFencingMasterChoices(TownUtf8Chain& text, bool useUtf8)
{
    if (!useUtf8) {
        g_textFormatter.AppendText(s_governorFencingMasterChoices);
        return;
    }

    const char* source = s_governorFencingMasterChoices;
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
    if (s_governorFencingMasterTestFailure == 2) {
        source = "\xC0"; // Fail O43 after O42 has already been staged.
    }
#endif
    text.AppendLiteral(source, [] {
        g_textFormatter.AppendText(s_governorFencingMasterChoices);
    });
}
#endif

// g_warPeace is by nation, then the other nation, eight of each.
static __forceinline eWarPeace RelationOf(int nation, int other)
{
    return g_warPeace[nation * 8 + other];
}

// Governor fiancé challenge, C09 (O60–O62). O63 is a separate message with its own wrap width.
static const char s_governorFianceChallengeOpening[] =
    "'@RANK @PCNAME, I was so hoping you would return. ";
static const char s_governorFianceChallengeAttention[] =
    "However, your generous gift has come to the attention of my fiance, a very jealous senior "
    "lieutenant. ";
static const char s_governorFianceChallengeDuel[] =
    "In fact, he has challenged you to a duel upon your next visit!\n";
static const char s_governorFianceReturn[] =
    "As much as I detest the thought of bloodshed, I do hope that you will prove yourself to be "
    "a fearless swordsman upon your return.\n";

#ifdef PIRATES_MODERN
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
static int s_governorFianceChallengeTestFailure = 0;
#endif

static void BuildGovernorFianceChallengeText(TownUtf8Chain& text, int rankIndex)
{
    const char* opening = s_governorFianceChallengeOpening;
    const char* attention = s_governorFianceChallengeAttention;
    const char* duel = s_governorFianceChallengeDuel;
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
    if (s_governorFianceChallengeTestFailure == 1) {
        opening = "\xC0";
    } else if (s_governorFianceChallengeTestFailure == 2) {
        attention = "\xC0";
    } else if (s_governorFianceChallengeTestFailure == 3) {
        duel = "\xC0";
    }
#endif

    text.SetTokens(opening,
                   {GovernorRankArgument(rankIndex), TownUtf8Chain::Argument::Name(g_playerName)},
                   [rankIndex] {
                       g_textFormatter.SetText(s_governorFianceChallengeOpening, rankIndex, g_playerName);
                   });
    text.AppendLiteral(attention, [] {
        g_textFormatter.AppendText(s_governorFianceChallengeAttention);
    });
    text.AppendLiteral(duel, [] {
        g_textFormatter.AppendText(s_governorFianceChallengeDuel);
    });
}

static void SetGovernorFianceReturnText(TownUtf8Chain& text)
{
    const char* source = s_governorFianceReturn;
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
    if (s_governorFianceChallengeTestFailure == 4) {
        source = "\xC0"; // Fail only O63; the preceding O60-O62 chain remains successful.
    }
#endif
    text.SetLiteral(source, [] {
        g_textFormatter.SetText(s_governorFianceReturn);
    });
}

static void ShowGovernorFianceReturnMessage()
{
    if (g_textFormatter.m_language == LANGUAGE_RUSSIAN && !g_bTalkLikeAPirateDay) {
        TownUtf8Chain fianceReturnText;
        SetGovernorFianceReturnText(fianceReturnText);
        fianceReturnText.Wrap(48, 0);
        fianceReturnText.Publish();
    } else {
        g_textFormatter.SetText(s_governorFianceReturn);
        WordWrap(48, 0);
    }
}
#else
static void ShowGovernorFianceReturnMessage()
{
    g_textFormatter.SetText(s_governorFianceReturn);
    WordWrap(48, 0);
}
#endif


#ifdef PIRATES_MODERN
// Gameplay fix (FIX_AllegiancePledge): the allegiance follows only a promotion to a rank above every other, so ranks
// tied at the top (Duke with every crown, at the end) hold it where it was for good. A governor may offer his crown's
// allegiance to a player with a rank there as high as any he holds and no more favour with another crown.
static bool CanPledgeAllegiance(int nation)
{
    if (nation < NAT_Spanish || nation > NAT_Dutch || nation == g_player.allegiance || RankWith(nation) == R_None) {
        return false;
    }
    for (int other = NAT_Spanish; other <= NAT_Dutch; ++other) {
        if (other != nation && (RankWith(other) > RankWith(nation)
                                || g_player.favorWithNations[other] > g_player.favorWithNations[nation])) {
            return false;
        }
    }
    return true;
}

enum {
    PLEDGE_CHOICE_YES = 0,  // "Yes, I will serve the ... crown."
};

static const char s_governorAllegiancePledgeText[] =
    "@RANK @PCNAME, your deeds have not gone unnoticed at court. Would you swear your "
    "allegiance to the @NATIONALITY crown?\n I would be honored.\n Perhaps another time.\n";
#endif

#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
static bool s_governorEstateTestCapture = false;
static int s_governorEstateTestFailure = 0;
static int s_governorEstateLegacySetCalls = 0;
static int s_governorEstateLastLegacyMessage = 0;
static bool s_governorBlockadeTraderTestCapture = false;
static bool s_governorPledgeTestStopAfterPledge = false;
static bool s_governorPledgeTestExpectBox = false;
static int s_governorPledgeTestChoice = 1;
static int s_governorPledgeTestFailure = 0;
static int s_governorPledgeTestBoxCount = 0;
static int s_governorPledgeTestWrapCount = 0;
static int s_governorPledgeTestLegacyReplayCalls = 0;
static int s_governorPledgeTestDirectLegacySetCalls = 0;
static bool s_governorProposalTestExpectPrompt = false;
static bool s_governorProposalTestExpectReply = false;
static int s_governorProposalTestChoice = PROPOSAL_CHOICE_ASK;
static int s_governorProposalTestFailure = 0;
static int s_governorProposalTestPromptBoxCount = 0;
static int s_governorProposalTestReplyBoxCount = 0;
static int s_governorProposalTestPromptWrapCount = 0;
static int s_governorProposalTestReplyWrapCount = 0;
static int s_governorProposalTestPromptReplayCalls = 0;
static int s_governorProposalTestReplyReplayCalls = 0;
static int s_governorProposalTestPromptDirectSetCalls = 0;
static int s_governorProposalTestReplyDirectSetCalls = 0;
static int s_governorProposalTestWeddingMusicCalls = 0;
static char s_governorProposalTestPromptBuffer[sizeof(g_strBuffer)] = {};
static char s_governorProposalTestReplyBuffer[sizeof(g_strBuffer)] = {};
static char s_governorPledgeTestBuffer[sizeof(g_strBuffer)] = {};
static bool s_governorOpeningTestCapture = false;
static bool s_governorOpeningTestStopAfterGreeting = false;
static bool s_governorEventSummaryTestStopAfterSummaries = false;
static bool s_governorEventSummaryTestCountingBoxes = false;
static int s_governorEventSummaryTestBoxCount = 0;
static int s_governorEventSummaryTestWrapCount = 0;
static int s_governorEventSummaryTestFailure = GOV_SUMMARY_FAIL_NONE;
static char s_governorEventSummaryTestBuffer[sizeof(g_strBuffer)] = {};
static char s_governorEventSummaryRawBuffer[sizeof(g_strBuffer)] = {};

static void CaptureGovernorEventSummaryRawBufferForTesting(const TavernUtf8Chain* text)
{
    if (text == NULL) return;
    const char* raw = text->RawTextForTesting();
    if (raw == NULL) return;
    size_t length = 0;
    while (length < sizeof(s_governorEventSummaryRawBuffer) && raw[length] != '\0') {
        ++length;
    }
    if (length == sizeof(s_governorEventSummaryRawBuffer)) {
        s_governorEventSummaryRawBuffer[0] = '\0';
        return;
    }
    memcpy(s_governorEventSummaryRawBuffer, raw, length + 1);
}

enum eGovernorOpeningTestFailure {
    GOV_OPEN_FAIL_NONE = 0,
    GOV_OPEN_FAIL_O01 = 1,
    GOV_OPEN_FAIL_C01_FIRST = 2,
    GOV_OPEN_FAIL_C01_MIDDLE = 3,
    GOV_OPEN_FAIL_C01_LAST = 4,
    GOV_OPEN_FAIL_O05 = 5,
    GOV_OPEN_FAIL_O06 = 6,
};
static int s_governorOpeningTestFailure = GOV_OPEN_FAIL_NONE;
int GovernorPackage3ECaptureEstateBox(int x, int y, unsigned int timeoutMs, const char* text);
int GovernorPackage3ECaptureBlockadeTraderBox(int x, int y, unsigned int timeoutMs, const char* text);
int GovernorPackage3ECaptureMessageBox(int x, int y, unsigned int timeoutMs, const char* text);
#endif

static __forceinline int ShowGovernorBox(int x, int y, unsigned int timeoutMs)
{
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
    if (s_governorOpeningTestCapture) {
        if (s_governorEventSummaryTestCountingBoxes) {
            ++s_governorEventSummaryTestBoxCount;
        }
        const int capturedChoice = GovernorPackage3ECaptureMessageBox(x, y, timeoutMs, g_strBuffer);
        if (s_governorPledgeTestExpectBox) {
            s_governorPledgeTestExpectBox = false;
            ++s_governorPledgeTestBoxCount;
            memcpy(s_governorPledgeTestBuffer, g_strBuffer, sizeof(s_governorPledgeTestBuffer));
            return s_governorPledgeTestChoice;
        }
        if (s_governorProposalTestExpectPrompt) {
            s_governorProposalTestExpectPrompt = false;
            ++s_governorProposalTestPromptBoxCount;
            memcpy(s_governorProposalTestPromptBuffer, g_strBuffer, sizeof(s_governorProposalTestPromptBuffer));
            return s_governorProposalTestChoice;
        }
        if (s_governorProposalTestExpectReply) {
            s_governorProposalTestExpectReply = false;
            ++s_governorProposalTestReplyBoxCount;
            memcpy(s_governorProposalTestReplyBuffer, g_strBuffer, sizeof(s_governorProposalTestReplyBuffer));
        }
        return capturedChoice;
    }
    if (s_governorEstateTestCapture) {
        return GovernorPackage3ECaptureEstateBox(x, y, timeoutMs, g_strBuffer);
    }
    if (s_governorBlockadeTraderTestCapture) {
        return GovernorPackage3ECaptureBlockadeTraderBox(x, y, timeoutMs, g_strBuffer);
    }
#endif
    return ShowMessageBox(x, y, "", 0, timeoutMs, (MessageBoxSceneFn)DrawTownScene, NULL, -1, false, false);
}


#ifdef PIRATES_MODERN
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
static int s_governorBlockadeTraderTestFailure = 0;
#endif
#endif

// The ship producers and every gameplay write are completed before either formatter chain is published.
// The two notices deliberately have separate owners: a failure in one message can only replay that message.
static bool ShowGovernorBlockadeTraderOffer(int cityIndex, int enemyCity, CityStats& stats)
{
#ifdef PIRATES_MODERN
    TownUtf8Chain brigNotice;
    TownUtf8Chain traderSighting;
    bool useUtf8BrigNotice = false;
    bool useUtf8TraderSighting = false;
#endif

    const CityStats& enemy = g_cityStats[enemyCity];
    if (g_difficulty >= DIF_Adventurer) {
        int shipIndex = SpawnShip(cityIndex, ST_Brig);
#ifdef PIRATES_BUGFIX
        // SpawnShip returns -1 when every ship slot is taken; the original fills in g_ships[-1] first.
        if (shipIndex == -1) {
            return false;
        }
#endif
        Ship& brig = g_ships[shipIndex];
        brig.destinationCity = (short)enemyCity;
        brig.flags = (eShipFlags)(brig.flags | SF_TippedOff);
        brig.career = CAR_Raider;
        brig.maneuverability = s_governorBrigManeuverability;
        brig.startingCity = (short)GetCityNearShip(shipIndex);
        if (shipIndex == -1) {
            return false;
        }
        GetShipName(shipIndex);

        // Snapshot the completed producer outputs once. The formatter and its fallback must never re-run
        // SpawnShip, GetCityNearShip, GetShipName, or any random selection.
        const NameRecord shipNameSnapshot = g_sTmpShipName;
        const NameRecord cityNameSnapshot = g_cityNames[enemyCity];
        const int nationalitySnapshot = (int)enemy.nation;
        static const char source[] =
            "I am about to send the Brig '@SHIPNAME' to blockade @CITYNAME. Perhaps you would "
            "like to tag along and pluck a few @NATIONALITY prizes!\n";
#ifdef PIRATES_MODERN
        if (g_textFormatter.m_language == LANGUAGE_RUSSIAN && !g_bTalkLikeAPirateDay) {
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
            const TownUtf8Chain::Argument shipNameArgument = s_governorBlockadeTraderTestFailure == 1
                ? TownUtf8Chain::Argument::Number(0)
                : TownUtf8Chain::Argument::Name(shipNameSnapshot);
#else
            const TownUtf8Chain::Argument shipNameArgument = TownUtf8Chain::Argument::Name(shipNameSnapshot);
#endif
            brigNotice.SetTokens(source,
                {shipNameArgument,
                 TownUtf8Chain::Argument::Name(cityNameSnapshot),
                 TownUtf8Chain::Argument::ListIndex(static_cast<std::size_t>(nationalitySnapshot))},
                [shipNameSnapshot, cityNameSnapshot, nationalitySnapshot] {
                    g_textFormatter.SetText(source, shipNameSnapshot, cityNameSnapshot, nationalitySnapshot);
                });
            useUtf8BrigNotice = true;
        } else
#endif
        {
            g_textFormatter.SetText(source, shipNameSnapshot, cityNameSnapshot, nationalitySnapshot);
        }
        SetMessagePicture(PIC_SHIP_CLASS + ST_Brig % s_governorShipClasses, stats.nation);
    } else {
        int shipIndex = SpawnTradeShip(cityIndex);
        if (shipIndex == -1) {
            return false;
        }
        Ship& trader = g_ships[shipIndex];
        trader.nation = enemy.nation;
        trader.type = (short)(rand() % s_governorShipTiers * s_governorShipClasses + ST_CoastalBarque);
        trader.destinationCity = (short)enemyCity;
        trader.flags = (eShipFlags)(trader.flags | SF_TippedOff);
        int quarter = g_shipTypes[trader.type].maxCrew / 4;
        int extra = quarter > 0 ? rand() % quarter : 0;
        trader.crewCount = (short)(g_shipTypes[trader.type].maxCrew / 4 + extra);
        quarter = g_shipTypes[trader.type].maxCannons / 4;
        extra = quarter > 0 ? rand() % quarter : 0;
        // an even number of cannon
        trader.cannon = (short)((g_shipTypes[trader.type].maxCannons / 4 + extra + 1) & 0xfe);
        int gold = rand() % s_governorTraderGoldSpread;
        trader.stock.normal.spice = s_governorTraderCargo;
        trader.stock.normal.luxuries = s_governorTraderCargo;
        trader.maneuverability = s_governorTraderManeuverability;
        trader.stock.normal.gold += (short)(gold + s_governorTraderGold);

        // Snapshot the completed ship setup. Formatting fallback is intentionally limited to the old SetText call.
        const int nationalitySnapshot = (int)trader.nation;
        const int shipTypeSnapshot = (int)trader.type;
        static const char source[] =
            "In fact a juicy @NATIONALITY @SHIPTYPE was seen this morning headed in that "
            "direction!\n";
#ifdef PIRATES_MODERN
        if (g_textFormatter.m_language == LANGUAGE_RUSSIAN && !g_bTalkLikeAPirateDay) {
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
            const TownUtf8Chain::Argument nationalityArgument = s_governorBlockadeTraderTestFailure == 2
                ? TownUtf8Chain::Argument::Number(nationalitySnapshot)
                : TownUtf8Chain::Argument::ListIndex(static_cast<std::size_t>(nationalitySnapshot));
#else
            const TownUtf8Chain::Argument nationalityArgument =
                TownUtf8Chain::Argument::ListIndex(static_cast<std::size_t>(nationalitySnapshot));
#endif
            traderSighting.SetTokens(source,
                {nationalityArgument,
                 TownUtf8Chain::Argument::ListIndex(static_cast<std::size_t>(shipTypeSnapshot))},
                [nationalitySnapshot, shipTypeSnapshot] {
                    g_textFormatter.SetText(source, nationalitySnapshot, shipTypeSnapshot);
                });
            useUtf8TraderSighting = true;
        } else
#endif
        {
            g_textFormatter.SetText(source, nationalitySnapshot, shipTypeSnapshot);
        }

        g_cityLastShipTicks[cityIndex] = g_elapsedGameTicks;
        SetMessagePicture(PIC_SHIP_CLASS + ST_CoastalBarque, enemy.nation);
        g_gameFlags |= GF_PassingTime;
        for (int move = 0; move < s_governorTraderHeadStart; ++move) {
            MoveShip(shipIndex);
        }
        g_gameFlags &= ~GF_PassingTime;
    }
    PlayTownSceneAnimation(GOVERNOR_ANIM_PLUCK_PRIZES);
    g_pendingScreenFlash = s_governorBoxAnchor;
#ifdef PIRATES_MODERN
    if (useUtf8BrigNotice) {
        brigNotice.Wrap(40, 0);
        brigNotice.Publish();
    } else if (useUtf8TraderSighting) {
        traderSighting.Wrap(40, 0);
        traderSighting.Publish();
    } else
#endif
    {
        WordWrap(40, 0);
    }
    ShowGovernorBox(g_hudWidth / 4, g_hudHeight / 16, MESSAGE_BOX_NO_TIMEOUT);
    StopTownDialogSounds();
    g_tavernHighlightMask = s_governorHighlightProps;
    return true;
}

#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
bool GovernorTestRunBlockadeTraderOffer(int cityIndex, int enemyCity, int difficulty, int failure)
{
    g_difficulty = difficulty;
    s_governorBlockadeTraderTestFailure = failure;
    s_governorBlockadeTraderTestCapture = true;
    const bool shown = ShowGovernorBlockadeTraderOffer(cityIndex, enemyCity, g_cityStats[cityIndex]);
    s_governorBlockadeTraderTestCapture = false;
    s_governorBlockadeTraderTestFailure = 0;
    return shown;
}
#endif


// Diplomatic war/treaty summary, C02 (O07-O18). The complete chain owns the buffer through
// WordWrap(48, 0); atWarMask and enemies remain outputs consumed by later gameplay logic.
#ifdef PIRATES_MODERN
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
static int s_governorDiplomacyTestFailure = 0;
#endif

static void BuildGovernorDiplomacySummaryUtf8(TownUtf8Chain& text, CityStats& stats,
                                               int& atWarMask, int& enemies)
{
    const bool runOn = GovernorListsRunOn();
    const int rank = RankWith(stats.nation);
    const char* source = runOn
        ? (rank == R_None ? "You may be interested to know that we are at War with "
                          : "As you know we are at War with ")
        : (rank == R_None ? "You may be interested to know that we are at War with:"
                          : "As you know we are at War with:");
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
    if (s_governorDiplomacyTestFailure == 1) source = "\xC0";
#endif
    text.SetLiteral(source, [source = (rank == R_None
        ? (runOn ? "You may be interested to know that we are at War with "
                 : "You may be interested to know that we are at War with:")
        : (runOn ? "As you know we are at War with "
                 : "As you know we are at War with:"))] {
        g_textFormatter.SetText(source);
    });

    atWarMask = 0;
    int warCount = 0;
    for (int other = 0; other < NAT_Pirate; ++other) {
        if (RelationOf(stats.nation, other) == WP_War) {
            atWarMask |= 1 << other;
            warCount++;
        }
    }
    enemies = 0;
    for (int other = 0; other < NAT_Pirate; ++other) {
        if (RelationOf(stats.nation, other) == WP_War) {
            if (!runOn) {
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
                const char* bullet = s_governorDiplomacyTestFailure == 2 ? "\xC0" : "\n- ";
#else
                const char* bullet = "\n- ";
#endif
                text.AppendLiteral(bullet, [] { strcat(g_strBuffer, "\n- "); });
            } else if (enemies != 0) {
                if (enemies == warCount - 1) {
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
                    const char* conjunction = s_governorDiplomacyTestFailure == 2 ? "\xC0" : " and ";
#else
                    const char* conjunction = " and ";
#endif
                    text.AppendLiteral(conjunction, [] { g_textFormatter.AppendText(" and "); });
                } else {
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
                    const char* comma = s_governorDiplomacyTestFailure == 2 ? "\xC0" : ", ";
#else
                    const char* comma = ", ";
#endif
                    text.AppendLiteral(comma, [] { strcat(g_strBuffer, ", "); });
                }
            }
            const char* nationText = nullptr;
            switch (other) {
                case NAT_Spanish: nationText = "the evil Spanish"; break;
                case NAT_English: nationText = "the perfidious English"; break;
                case NAT_French: nationText = "the slimy French"; break;
                case NAT_Dutch: nationText = "the greedy Dutch"; break;
            }
            if (nationText != nullptr) {
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
                if (s_governorDiplomacyTestFailure == 3) nationText = "\xC0";
#endif
                text.AppendLiteral(nationText, [other] {
                    switch (other) {
                        case NAT_Spanish: g_textFormatter.AppendText("the evil Spanish"); break;
                        case NAT_English: g_textFormatter.AppendText("the perfidious English"); break;
                        case NAT_French: g_textFormatter.AppendText("the slimy French"); break;
                        case NAT_Dutch: g_textFormatter.AppendText("the greedy Dutch"); break;
                    }
                });
            }
            enemies++;
        }
    }
    if (enemies == 0) {
        source = rank == R_None
            ? "You may be interested to know that we are at peace with our neighbors."
            : "As you know we are at peace with our neighbors.";
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
        if (s_governorDiplomacyTestFailure == 4) source = "\xC0";
#endif
        text.SetLiteral(source, [rank] {
            g_textFormatter.SetText(rank == R_None
                ? "You may be interested to know that we are at peace with our neighbors."
                : "As you know we are at peace with our neighbors.");
        });
    } else {
        if (runOn) {
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
            source = s_governorDiplomacyTestFailure == 4 ? "\xC0" : ".";
#else
            source = ".";
#endif
            text.AppendLiteral(source, [] { strcat(g_strBuffer, "."); });
        } else {
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
            source = s_governorDiplomacyTestFailure == 4 ? "\xC0" : "\n";
#else
            source = "\n";
#endif
            text.AppendLiteral(source, [] { strcat(g_strBuffer, "\n"); });
        }
    }

    int treatyCount = 0;
    for (int other = 0; other < NAT_Pirate; ++other) {
        if (RelationOf(stats.nation, other) == WP_PeaceTreaty) {
            treatyCount++;
        }
    }
    int treaties = 0;
    for (int other = 0; other < NAT_Pirate; ++other) {
        if (RelationOf(stats.nation, other) == WP_PeaceTreaty) {
            if (runOn) {
                if (treaties == 0) {
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
                    source = s_governorDiplomacyTestFailure == 5 ? "\xC0" : " We have a peace treaty with ";
#else
                    source = " We have a peace treaty with ";
#endif
                    text.AppendLiteral(source, [] { g_textFormatter.AppendText(" We have a peace treaty with "); });
                } else if (treaties == treatyCount - 1) {
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
                    source = s_governorDiplomacyTestFailure == 5 ? "\xC0" : " and ";
#else
                    source = " and ";
#endif
                    text.AppendLiteral(source, [] { g_textFormatter.AppendText(" and "); });
                } else {
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
                    source = s_governorDiplomacyTestFailure == 5 ? "\xC0" : ", ";
#else
                    source = ", ";
#endif
                    text.AppendLiteral(source, [] { strcat(g_strBuffer, ", "); });
                }
            } else {
                if (treaties == 0) {
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
                    source = s_governorDiplomacyTestFailure == 5 ? "\xC0" : "We have a peace treaty with:";
#else
                    source = "We have a peace treaty with:";
#endif
                    text.AppendLiteral(source, [] { g_textFormatter.AppendText("We have a peace treaty with:"); });
                }
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
                source = s_governorDiplomacyTestFailure == 5 ? "\xC0" : "\n- ";
#else
                source = "\n- ";
#endif
                text.AppendLiteral(source, [] { strcat(g_strBuffer, "\n- "); });
            }
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
            source = s_governorDiplomacyTestFailure == 6 ? "\xC0" : "the @NATIONALITY";
#else
            source = "the @NATIONALITY";
#endif
            text.AppendTokens(source, {TownUtf8Chain::Argument::ListIndex(static_cast<std::size_t>(other))},
                              [other] { g_textFormatter.AppendText("the @NATIONALITY", other); });
            treaties++;
        }
    }
    if (runOn && treaties != 0) {
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
        source = s_governorDiplomacyTestFailure == 7 ? "\xC0" : ".";
#else
        source = ".";
#endif
        text.AppendLiteral(source, [] { strcat(g_strBuffer, "."); });
    }
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
    source = s_governorDiplomacyTestFailure == 8 ? "\xC0" : "\n";
#else
    source = "\n";
#endif
    text.AppendLiteral(source, [] { strcat(g_strBuffer, "\n"); });
}
#endif

static void BuildGovernorDiplomacySummaryLegacy(CityStats& stats, int& atWarMask, int& enemies)
{
    const char* format;
    if (GovernorListsRunOn()) {
        if (RankWith(stats.nation) == R_None) {
            format = "You may be interested to know that we are at War with ";
        } else {
            format = "As you know we are at War with ";
        }
    } else if (RankWith(stats.nation) == R_None) {
        format = "You may be interested to know that we are at War with:";
    } else {
        format = "As you know we are at War with:";
    }
    g_textFormatter.SetText(format);
    atWarMask = 0;
    int warCount = 0;
    for (int other = 0; other < NAT_Pirate; ++other) {
        if (RelationOf(stats.nation, other) == WP_War) {
            atWarMask |= 1 << other;
            warCount++;
        }
    }
    enemies = 0;
    for (int other = 0; other < NAT_Pirate; ++other) {
        if (RelationOf(stats.nation, other) == WP_War) {
            if (!GovernorListsRunOn()) {
                strcat(g_strBuffer, "\n- ");
            } else if (enemies != 0) {
                if (enemies == warCount - 1) {
                    g_textFormatter.AppendText(" and ");
                } else {
                    strcat(g_strBuffer, ", ");
                }
            }
            switch (other) {
                case NAT_Spanish: g_textFormatter.AppendText("the evil Spanish"); break;
                case NAT_English: g_textFormatter.AppendText("the perfidious English"); break;
                case NAT_French: g_textFormatter.AppendText("the slimy French"); break;
                case NAT_Dutch: g_textFormatter.AppendText("the greedy Dutch"); break;
            }
            enemies++;
        }
    }
    if (enemies == 0) {
        if (RankWith(stats.nation) == R_None) {
            g_textFormatter.SetText("You may be interested to know that we are at peace with our neighbors.");
        } else {
            g_textFormatter.SetText("As you know we are at peace with our neighbors.");
        }
    } else if (GovernorListsRunOn()) {
        strcat(g_strBuffer, ".");
    } else {
        strcat(g_strBuffer, "\n");
    }
    int treatyCount = 0;
    for (int other = 0; other < NAT_Pirate; ++other) {
        if (RelationOf(stats.nation, other) == WP_PeaceTreaty) {
            treatyCount++;
        }
    }
    int treaties = 0;
    for (int other = 0; other < NAT_Pirate; ++other) {
        if (RelationOf(stats.nation, other) == WP_PeaceTreaty) {
            if (GovernorListsRunOn()) {
                if (treaties == 0) {
                    g_textFormatter.AppendText(" We have a peace treaty with ");
                } else if (treaties == treatyCount - 1) {
                    g_textFormatter.AppendText(" and ");
                } else {
                    strcat(g_strBuffer, ", ");
                }
            } else {
                if (treaties == 0) {
                    g_textFormatter.AppendText("We have a peace treaty with:");
                }
                strcat(g_strBuffer, "\n- ");
            }
            g_textFormatter.AppendText("the @NATIONALITY", other);
            treaties++;
        }
    }
    if (GovernorListsRunOn() && treaties != 0) {
        strcat(g_strBuffer, ".");
    }
    strcat(g_strBuffer, "\n");
}

static void ShowGovernorDiplomacySummary(CityStats& stats, int& atWarMask, int& enemies)
{
#ifdef PIRATES_MODERN
    const bool useUtf8 = g_textFormatter.m_language == LANGUAGE_RUSSIAN && !g_bTalkLikeAPirateDay;
    if (useUtf8) {
        TownUtf8Chain text;
        BuildGovernorDiplomacySummaryUtf8(text, stats, atWarMask, enemies);
        text.Wrap(48, 0);
        text.Publish();
    } else {
        BuildGovernorDiplomacySummaryLegacy(stats, atWarMask, enemies);
        WordWrap(48, 0);
    }
#else
    BuildGovernorDiplomacySummaryLegacy(stats, atWarMask, enemies);
    WordWrap(48, 0);
#endif
}

#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
bool GovernorTestRunDiplomacySummary(int cityIndex, int failOperation, bool forceLegacy,
                                      int expectedAtWarMask, int expectedEnemies)
{
    s_governorDiplomacyTestFailure = failOperation;
    int atWarMask = 0;
    int enemies = 0;
    if (forceLegacy) {
        BuildGovernorDiplomacySummaryLegacy(g_cityStats[cityIndex], atWarMask, enemies);
        WordWrap(48, 0);
    } else {
        ShowGovernorDiplomacySummary(g_cityStats[cityIndex], atWarMask, enemies);
    }
    s_governorDiplomacyTestFailure = 0;
    return atWarMask == expectedAtWarMask && enemies == expectedEnemies;
}
#endif


static const char s_governorJewelryOpening[] =
    "'@RANK @PCNAME, I understand you are quite a successful young swashbuckler. ";
static const char s_governorJewelryContinuation[] =
    "I have always dreamt of wearing a flashing ruby ring or sparkling diamond necklace. "
    "Perhaps you shall come upon one in your travels.'";
static const char s_governorJewelryEmptyAnswer[] = "\n I hope that I shall, madam.\n";
static const char s_governorJewelryOneAnswer[] = "\n I just happen to have @APROP1!\n";
static const char s_governorJewelryTwoAnswer[] = "\n I just happen to have @APROP2!\n";
static const char s_governorJewelryUmmmAnswer[] = " Ummm, I wouldn't know where to look.\n";
static const char s_governorJewelryThanks[] =
    "Oh my goodness, you shouldn't.\nWell OK. I'm overwhelmed!\n";

#ifdef PIRATES_MODERN
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
static int s_governorJewelryTestFailure = 0;
static int s_governorJewelryTestChoice = 0;
int GovernorPackage3ECaptureJewelryBox(int x, int y, unsigned int timeoutMs,
                                       const char* text, int choice);
void GovernorPackage3ERecordJewelryOperation(int operation);
#endif

static void BuildGovernorJewelryRequestText(TownUtf8Chain& text, int rankIndex)
{
    const char* source = s_governorJewelryOpening;
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
    if (s_governorJewelryTestFailure == 1) {
        source = "\xC0"; // Fail O53; the callback retains the original production source and arguments.
    }
#endif
    text.SetTokens(source,
                   {GovernorRankArgument(rankIndex), TownUtf8Chain::Argument::Name(g_playerName)},
                   [rankIndex] {
                       g_textFormatter.SetText(s_governorJewelryOpening, rankIndex, g_playerName);
                   });

    source = s_governorJewelryContinuation;
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
    if (s_governorJewelryTestFailure == 2) source = "\xC0";
#endif
    text.AppendLiteral(source, [] {
        g_textFormatter.AppendText(s_governorJewelryContinuation);
    });

    if (g_player.specialItems[IT_Jewelry] == 0) {
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
        GovernorPackage3ERecordJewelryOperation(55); // Observe the production O55 branch.
#endif
        source = s_governorJewelryEmptyAnswer;
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
        if (s_governorJewelryTestFailure == 3) source = "\xC0";
#endif
        text.AppendLiteral(source, [] {
            g_textFormatter.AppendText(s_governorJewelryEmptyAnswer);
        });
    } else {
        if (g_player.specialItems[IT_Jewelry] == 1) {
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
            GovernorPackage3ERecordJewelryOperation(56); // Observe the production O56/APROP1 branch.
#endif
            source = s_governorJewelryOneAnswer;
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
            if (s_governorJewelryTestFailure == 4) source = "\xC0";
#endif
            text.AppendTokens(source, {TownUtf8Chain::Argument::ListIndex(IT_Jewelry)}, [] {
                g_textFormatter.AppendText(s_governorJewelryOneAnswer, IT_Jewelry);
            });
        }
        if (g_player.specialItems[IT_Jewelry] == 2) {
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
            GovernorPackage3ERecordJewelryOperation(57); // Observe the production O57/APROP2 branch.
#endif
            source = s_governorJewelryTwoAnswer;
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
            if (s_governorJewelryTestFailure == 5) source = "\xC0";
#endif
            text.AppendTokens(source, {TownUtf8Chain::Argument::ListIndex(IT_Jewelry)}, [] {
                g_textFormatter.AppendText(s_governorJewelryTwoAnswer, IT_Jewelry);
            });
        }
        source = s_governorJewelryUmmmAnswer;
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
        if (s_governorJewelryTestFailure == 6) {
            source = "\xC0"; // Fail the final O58 after the preceding fragments were staged.
        }
#endif
        text.AppendLiteral(source, [] {
            g_textFormatter.AppendText(s_governorJewelryUmmmAnswer);
        });
    }
}
#endif


static void SetGovernorJewelryThanks()
{
#ifdef PIRATES_MODERN
    const bool useUtf8 = g_textFormatter.m_language == LANGUAGE_RUSSIAN && !g_bTalkLikeAPirateDay;
    if (useUtf8) {
        TownUtf8Chain thanksText;
        const char* source = s_governorJewelryThanks;
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
        if (s_governorJewelryTestFailure == 7) {
            source = "\xC0"; // Exercise only O59's SetText fallback.
        }
#endif
        thanksText.SetLiteral(source, [] {
            g_textFormatter.SetText(s_governorJewelryThanks);
        });
        thanksText.Publish();
    } else {
        g_textFormatter.SetText(s_governorJewelryThanks);
    }
#else
    g_textFormatter.SetText(s_governorJewelryThanks);
#endif
}

static void ShowGovernorJewelryRequest(CityStats& stats, City& town)
{
#ifdef PIRATES_MODERN
    TownUtf8Chain jewelryText;
    const bool useUtf8 = g_textFormatter.m_language == LANGUAGE_RUSSIAN && !g_bTalkLikeAPirateDay;
    if (useUtf8) {
        BuildGovernorJewelryRequestText(jewelryText, RankWith(stats.nation));
        jewelryText.Wrap(56, 0);
        jewelryText.Publish();
    } else {
        g_textFormatter.SetText(s_governorJewelryOpening, RankWith(stats.nation), g_playerName);
        g_textFormatter.AppendText(s_governorJewelryContinuation);
        if (g_player.specialItems[IT_Jewelry] == 0) {
            g_textFormatter.AppendText(s_governorJewelryEmptyAnswer);
        } else {
            if (g_player.specialItems[IT_Jewelry] == 1) {
                g_textFormatter.AppendText(s_governorJewelryOneAnswer, IT_Jewelry);
            }
            if (g_player.specialItems[IT_Jewelry] == 2) {
                g_textFormatter.AppendText(s_governorJewelryTwoAnswer, IT_Jewelry);
            }
            g_textFormatter.AppendText(s_governorJewelryUmmmAnswer);
        }
        WordWrap(56, 0);
    }
#else
    g_textFormatter.SetText(s_governorJewelryOpening, RankWith(stats.nation), g_playerName);
    g_textFormatter.AppendText(s_governorJewelryContinuation);
    if (g_player.specialItems[IT_Jewelry] == 0) {
        g_textFormatter.AppendText(s_governorJewelryEmptyAnswer);
    } else {
        if (g_player.specialItems[IT_Jewelry] == 1) {
            g_textFormatter.AppendText(s_governorJewelryOneAnswer, IT_Jewelry);
        }
        if (g_player.specialItems[IT_Jewelry] == 2) {
            g_textFormatter.AppendText(s_governorJewelryTwoAnswer, IT_Jewelry);
        }
        g_textFormatter.AppendText(s_governorJewelryUmmmAnswer);
    }
    WordWrap(56, 0);
#endif

    g_pendingScreenFlash = s_governorBoxAnchor;
    PlayTownSceneAnimation(DAUGHTER_ANIM_RING_REQUEST);
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
    const int choice = GovernorPackage3ECaptureJewelryBox(
        g_hudWidth / 8, s_governorDaughterTop, MESSAGE_BOX_NO_TIMEOUT, g_strBuffer,
        s_governorJewelryTestChoice);
#else
    const int choice = ShowGovernorBox(g_hudWidth / 8, s_governorDaughterTop, MESSAGE_BOX_NO_TIMEOUT);
#endif
    StopTownDialogSounds();
    if (choice == JEWELRY_CHOICE_GIVE && g_player.specialItems[IT_Jewelry] != 0) {
        SetGovernorJewelryThanks();
        char jewelry = g_player.specialItems[IT_Jewelry];
        town.romanceProgress++;
        town.playerFavor++;
        town.totalDanceScore += jewelry * s_daughterJewelryDanceScore;
        g_player.specialItems[IT_Jewelry] = jewelry - 1;
        PlayTownSceneAnimation(DAUGHTER_ANIM_JEWELRY_GIVEN);
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
        GovernorPackage3ECaptureJewelryBox(g_hudWidth / 4, 16, MESSAGE_BOX_NO_TIMEOUT, g_strBuffer, -1);
#else
        ShowGovernorBox(g_hudWidth / 4, 16, MESSAGE_BOX_NO_TIMEOUT);
#endif
        StopTownDialogSounds();
    } else {
        PlayTownSceneAnimation(g_player.specialItems[IT_Jewelry] == 0
                                   ? DAUGHTER_ANIM_RING_HOPE
                                   : DAUGHTER_ANIM_JEWELRY_KEPT);
        g_strBuffer[0] = '\0';
        g_sceneEndsBoxWait = 1;
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
        GovernorPackage3ECaptureJewelryBox(g_hudWidth / 4, 16, s_governorWaitTimeout, g_strBuffer, -1);
#else
        ShowGovernorBox(g_hudWidth / 4, 16, s_governorWaitTimeout);
#endif
        StopTownDialogSounds();
        town.totalDanceScore -= town.totalDanceScore / 10;
        g_sceneEndsBoxWait = 0;
    }
}

#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
bool GovernorTestRunJewelryRequest(int cityIndex, int inventory, int choice, int failOperation)
{
    s_governorJewelryTestFailure = failOperation;
    s_governorJewelryTestChoice = choice;
    g_player.specialItems[IT_Jewelry] = static_cast<char>(inventory);
    ShowGovernorJewelryRequest(g_cityStats[cityIndex], g_cities[cityIndex]);
    s_governorJewelryTestFailure = 0;
    s_governorJewelryTestChoice = 0;
    return true;
}
#endif

static bool CompleteGovernorPromotion(CityStats& stats, City& town, int cityIndex)
{
#ifdef PIRATES_MODERN
    TownUtf8Chain promotionText;
    const bool useUtf8Promotion = g_textFormatter.m_language == LANGUAGE_RUSSIAN;
#endif
    bool promoted = false;
    if (g_player.promotions[stats.nation] < R_Duke) {
        g_player.promotions[stats.nation]++;
        const int promotionNationIndex = (int)stats.nation;
        const int promotedRankIndex = (int)g_player.promotions[stats.nation];
#ifdef PIRATES_MODERN
        SetGovernorPromotionAnnouncement(promotionText, useUtf8Promotion,
                                         promotionNationIndex, promotedRankIndex);
#else
        g_textFormatter.SetText("In recognition of your service to the @NATIONALITY crown, I am pleased to promote you "
                          "to the rank of @RANK, Congratulations! ",
                          promotionNationIndex, promotedRankIndex);
#endif
        g_player.promotionCities[stats.nation] = (short)cityIndex;
        const int rankBonusIndex = (int)RankWith(stats.nation);
#ifdef PIRATES_MODERN
        AppendGovernorPromotionRankBonus(promotionText, useUtf8Promotion,
                                         rankBonusIndex, promotionNationIndex);
#else
        g_textFormatter.AppendText("(@RANKBONUS in @NATIONALITY ports)\n",
                                   rankBonusIndex, promotionNationIndex);
#endif
        town.playerFavor++;
        RedressTownScenePlayer(cityIndex, -1);
        QueuePlaySound2D(S2D_Generic_FameSting, -1, -1, -1, NULL, -1.0f, -1);
        g_topPirates[0].promotionsEarned++;
#ifdef PIRATES_MODERN
        promoted = true;
#endif
    }
    bool highest = true;
    for (int other = 0; other <= NAT_Dutch; ++other) {
        if (other != stats.nation && RankWith(other) >= RankWith(stats.nation)) {
            highest = false;
        }
    }
    if (highest) {
        g_player.allegiance = stats.nation;
    }
    stats.flags = (eCityFlags)(stats.flags | CF_PromotedThisVisit);
    PlayTownSceneAnimation(RankWith(stats.nation) > R_LetterOfMarque ? GOVERNOR_ANIM_PROMOTE : GOVERNOR_ANIM_LETTER);
#ifdef PIRATES_MODERN
    if (useUtf8Promotion) {
        promotionText.Wrap(48, 0);
        promotionText.Publish();
    } else {
        WordWrap(48, 0);
    }
#else
    WordWrap(48, 0);
#endif
    if (g_player.stock[GT_Gold] >= 0) {
        g_pendingScreenFlash = s_governorBoxAnchor;
        ShowGovernorBox(g_hudWidth / 12, g_hudHeight / 16, MESSAGE_BOX_NO_TIMEOUT);
        StopTownDialogSounds();
    }
    AddLogEvent(LE_PlayerGotPromoted, RankWith(stats.nation) | stats.nation << 4, 0, 0);
    g_player.morale++;
    return promoted;
}

#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
bool GovernorTestFormatPromotionText(int nationalityIndex, int rankIndex, int rankBonusIndex,
                                     int failOperation)
{
    s_governorPromotionTestFailure = failOperation;
    TownUtf8Chain text;
    SetGovernorPromotionAnnouncement(text, true, nationalityIndex, rankIndex);
    AppendGovernorPromotionRankBonus(text, true, rankBonusIndex, nationalityIndex);
    const bool formattedAsUtf8 = text.Publish();
    s_governorPromotionTestFailure = 0;
    return formattedAsUtf8;
}

bool GovernorTestRunPromotion(int cityIndex, int failOperation)
{
    s_governorPromotionTestFailure = failOperation;
    const bool promoted = CompleteGovernorPromotion(g_cityStats[cityIndex], g_cities[cityIndex], cityIndex);
    s_governorPromotionTestFailure = 0;
    return promoted;
}
#endif

// The town scene's sounds for the city last visited, by its nation and its daughter's beauty.
static __forceinline void StartGovernorSceneSounds(bool newMusic)
{
    StartMansionSounds(g_cityStats[g_lastCityVisited].nation, g_cities[g_lastCityVisited].daughterBeauty % 4, newMusic);
}

static __forceinline void RestoreTownCamera()
{
    if (g_townSceneModels[TSC_CAMERA] == 0) {
        PopCamera();
    } else {
        PushModelCamera(g_townSceneModels[TSC_CAMERA], "Camera All");
    }
}

#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
int GovernorPackage3ECaptureFencingMasterBox(int x, int y, unsigned int timeoutMs,
                                             const char* text, int choice);
void GovernorPackage3ERecordFencingStopMansionSounds(bool stopMusic);
void GovernorPackage3ERecordFencingPopCamera();
void GovernorPackage3ERecordFencingRestoreTownCamera();
void GovernorPackage3ERecordFencingStartGovernorSounds();
void GovernorPackage3ERecordFencingMusic();
#endif

static bool IsGovernorFencingMasterOfferRequired()
{
    return (g_gameFlags & GF_LostDuel) && g_difficulty < DIF_Adventurer;
}

static void ShowGovernorFencingMasterOffer(CityStats& stats)
{
#ifdef PIRATES_MODERN
    TownUtf8Chain fencingMasterText;
    const bool useUtf8 = g_textFormatter.m_language == LANGUAGE_RUSSIAN && !g_bTalkLikeAPirateDay;
    SetGovernorFencingMasterInvitation(fencingMasterText, useUtf8);
    AppendGovernorFencingMasterChoices(fencingMasterText, useUtf8);
#else
    g_textFormatter.SetText(s_governorFencingMasterInvitation);
    g_textFormatter.AppendText(s_governorFencingMasterChoices);
#endif

    PlayTownSceneAnimation(GOVERNOR_ANIM_PLUCK_PRIZES);
    g_pendingScreenFlash = s_governorBoxAnchor;
#ifdef PIRATES_MODERN
    if (useUtf8) {
        fencingMasterText.Wrap(48, 0);
        fencingMasterText.Publish();
    } else {
        WordWrap(48, 0);
    }
#else
    WordWrap(48, 0);
#endif

#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
    const int choice = GovernorPackage3ECaptureFencingMasterBox(
        g_hudWidth / 12, g_hudHeight / 16, MESSAGE_BOX_NO_TIMEOUT, g_strBuffer,
        s_governorFencingMasterTestChoice);
#else
    const int choice = ShowGovernorBox(g_hudWidth / 12, g_hudHeight / 16, MESSAGE_BOX_NO_TIMEOUT);
#endif
    StopTownDialogSounds();

    if (choice == FENCING_CHOICE_PRACTICE) {
        g_gameFlags |= GF_Practice;
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
        GovernorPackage3ERecordFencingStopMansionSounds(true);
        GovernorPackage3ERecordFencingPopCamera();
#else
        StopMansionSounds(true);
        PopCamera();
#endif
#ifdef PIRATES_MODERN
        if (useUtf8) {
            // O44 is consumed synchronously by Duel through g_strBuffer; it is not a dialog.
            TownUtf8Chain instructorLabel;
            const char* instructorSource = "Instructor";
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
            if (s_governorFencingMasterTestFailure == 3) {
                instructorSource = "\xC0"; // Deliberately invalid UTF-8 to exercise O44-only fallback.
            }
#endif
            instructorLabel.SetLiteral(instructorSource, [] { g_textFormatter.SetText("Instructor"); });
            instructorLabel.Publish();
        } else {
            g_textFormatter.SetText("Instructor");
        }
#else
        g_textFormatter.SetText("Instructor");
#endif
        DuelOutcome result;
        DuelOutcome outcome =
            *Duel(DST_GardenPool, &result, s_governorDuelNoCrew, s_governorDuelPlayerLevel, s_governorDuelNoCrew,
                  s_fencingMasterLevel, stats.nation, V_None, s_governorDuelNoPirateCaptain, NULL, NULL);
        if (outcome.wonLost == DO_Won) {
            g_gameFlags &= ~GF_LostDuel;
        }
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
        GovernorPackage3ERecordFencingRestoreTownCamera();
        GovernorPackage3ERecordFencingStartGovernorSounds();
        GovernorPackage3ERecordFencingMusic();
#else
        RestoreTownCamera();
        StartGovernorSceneSounds(true);
        QueuePlayMusic(S2D_Carib_Town_GovMansion_Music, true, s_governorMusicFade, true, -1, -1, -1, NULL, g_townMusicVariant);
#endif
        g_gameFlags &= ~GF_Practice;
    }
    g_gameFlags &= ~GF_LostDuel;
}

#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
bool GovernorTestRunFencingMasterOffer(int cityIndex, unsigned int gameFlags,
                                       int difficulty, int choice, int failOperation)
{
    g_gameFlags = gameFlags;
    g_difficulty = difficulty;
    s_governorFencingMasterTestChoice = choice;
    s_governorFencingMasterTestFailure = failOperation;
    if (!IsGovernorFencingMasterOfferRequired()) {
        s_governorFencingMasterTestChoice = 0;
        s_governorFencingMasterTestFailure = 0;
        return false;
    }

    ShowGovernorFencingMasterOffer(g_cityStats[cityIndex]);
    s_governorFencingMasterTestChoice = 0;
    s_governorFencingMasterTestFailure = 0;
    return true;
}
#endif

#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
int GovernorPackage3ECaptureFianceBox(int x, int y, unsigned int timeoutMs, const char* text);
#endif

static void ShowGovernorFianceChallenge(CityStats& stats, City& town)
{
    const int rankIndex = RankWith(stats.nation);
#ifdef PIRATES_MODERN
    TownUtf8Chain fianceText;
    const bool useUtf8 = g_textFormatter.m_language == LANGUAGE_RUSSIAN && !g_bTalkLikeAPirateDay;
    if (useUtf8) {
        BuildGovernorFianceChallengeText(fianceText, rankIndex);
        fianceText.Wrap(56, 0);
        fianceText.Publish();
    } else {
        g_textFormatter.SetText(s_governorFianceChallengeOpening, rankIndex, g_playerName);
        g_textFormatter.AppendText(s_governorFianceChallengeAttention);
        g_textFormatter.AppendText(s_governorFianceChallengeDuel);
        WordWrap(56, 0);
    }
#else
    g_textFormatter.SetText(s_governorFianceChallengeOpening, rankIndex, g_playerName);
    g_textFormatter.AppendText(s_governorFianceChallengeAttention);
    g_textFormatter.AppendText(s_governorFianceChallengeDuel);
    WordWrap(56, 0);
#endif

    PlayTownSceneAnimation(DAUGHTER_ANIM_FIANCE);
    g_pendingScreenFlash = s_governorBoxAnchor;
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
    GovernorPackage3ECaptureFianceBox(
        g_hudWidth / 8, s_governorDaughterTop, MESSAGE_BOX_NO_TIMEOUT, g_strBuffer);
#else
    ShowGovernorBox(g_hudWidth / 8, s_governorDaughterTop, MESSAGE_BOX_NO_TIMEOUT);
#endif
    StopTownDialogSounds();

    // O63 is a separate message and retains its own UTF-8 / legacy publication boundary.
    ShowGovernorFianceReturnMessage();
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
    GovernorPackage3ECaptureFianceBox(
        g_hudWidth / 6, 16, MESSAGE_BOX_NO_TIMEOUT, g_strBuffer);
#else
    ShowGovernorBox(g_hudWidth / 6, 16, MESSAGE_BOX_NO_TIMEOUT);
#endif
    StopTownDialogSounds();
    stats.flags = (eCityFlags)(stats.flags & ~CF_DaughterCameThisVisit);
    town.romanceProgress++;
}

#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
bool GovernorTestRunFianceChallenge(int cityIndex, int failOperation)
{
    s_governorFianceChallengeTestFailure = failOperation;
    ShowGovernorFianceChallenge(g_cityStats[cityIndex], g_cities[cityIndex]);
    s_governorFianceChallengeTestFailure = 0;
    return true;
}
#endif


// Governor suitor duel invitation, C10 (O64–O68). Keep each translated fragment
// separate so the complete dialogue, including both choices, publishes atomically.
static const char s_governorSuitorOpening[] =
    "'@RANK @PCNAME, I knew that your courage would not desert you. ";
static const char s_governorSuitorFountain[] =
    "My jealous fiance awaits you by the fountain. ";
static const char s_governorSuitorInjury[] =
    "I pray no harm will come to you.'\n";
static const char s_governorSuitorFight[] =
    " Have no fear madam, I will deal with him quickly.\n";
static const char s_governorSuitorForgotSword[] =
    " Oh darn, I forgot my sword.\n";
static const char s_governorSuitorLossOpening[] =
    "'My my, @RANK @PCNAME, I trust you are not seriously injured. ";
static const char s_governorSuitorLossFarewell[] =
    "Perhaps you would do well to meet my younger sister. Good bye.'\n";

#ifdef PIRATES_MODERN
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
static int s_governorSuitorInvitationTestFailure = 0;
static int s_governorSuitorInvitationTestChoice = 0;
static int s_governorSuitorLossTestFailure = 0;
static int s_governorSuitorDuelLabelTestFailure = 0;
#endif

static void BuildGovernorSuitorInvitationText(TownUtf8Chain& text, int rankIndex)
{
    const char* opening = s_governorSuitorOpening;
    const char* fountain = s_governorSuitorFountain;
    const char* injury = s_governorSuitorInjury;
    const char* fight = s_governorSuitorFight;
    const char* sword = s_governorSuitorForgotSword;
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
    if (s_governorSuitorInvitationTestFailure == 1) opening = "\xC0";
    if (s_governorSuitorInvitationTestFailure == 2) fountain = "\xC0";
    if (s_governorSuitorInvitationTestFailure == 3) injury = "\xC0";
    if (s_governorSuitorInvitationTestFailure == 4) fight = "\xC0";
    if (s_governorSuitorInvitationTestFailure == 5) sword = "\xC0";
#endif
    text.SetTokens(opening,
                   {GovernorRankArgument(rankIndex), TownUtf8Chain::Argument::Name(g_playerName)},
                   [rankIndex] { g_textFormatter.SetText(s_governorSuitorOpening, rankIndex, g_playerName); });
    text.AppendLiteral(fountain, [] { g_textFormatter.AppendText(s_governorSuitorFountain); });
    text.AppendLiteral(injury, [] { g_textFormatter.AppendText(s_governorSuitorInjury); });
    text.AppendLiteral(fight, [] { g_textFormatter.AppendText(s_governorSuitorFight); });
    text.AppendLiteral(sword, [] { g_textFormatter.AppendText(s_governorSuitorForgotSword); });
}

static void BuildGovernorSuitorLossText(TownUtf8Chain& text, int rankIndex)
{
    const char* opening = s_governorSuitorLossOpening;
    const char* farewell = s_governorSuitorLossFarewell;
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
    if (s_governorSuitorLossTestFailure == 1) opening = "\xC0";
    if (s_governorSuitorLossTestFailure == 2) farewell = "\xC0";
#endif
    text.SetTokens(opening,
                   {GovernorRankArgument(rankIndex), TownUtf8Chain::Argument::Name(g_playerName)},
                   [rankIndex] { g_textFormatter.SetText(s_governorSuitorLossOpening, rankIndex, g_playerName); });
    text.AppendLiteral(farewell, [] { g_textFormatter.AppendText(s_governorSuitorLossFarewell); });
}
#endif

#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
int GovernorPackage3ECaptureSuitorBox(int x, int y, unsigned int timeoutMs, const char* text, int choice);
#endif

static int ShowGovernorSuitorInvitation(CityStats& stats)
{
    const int rankIndex = RankWith(stats.nation);
#ifdef PIRATES_MODERN
    TownUtf8Chain suitorText;
    const bool useUtf8 = g_textFormatter.m_language == LANGUAGE_RUSSIAN && !g_bTalkLikeAPirateDay;
    if (useUtf8) {
        BuildGovernorSuitorInvitationText(suitorText, rankIndex);
        suitorText.Wrap(56, 0);
        suitorText.Publish();
    } else {
        g_textFormatter.SetText(s_governorSuitorOpening, rankIndex, g_playerName);
        g_textFormatter.AppendText(s_governorSuitorFountain);
        g_textFormatter.AppendText(s_governorSuitorInjury);
        g_textFormatter.AppendText(s_governorSuitorFight);
        g_textFormatter.AppendText(s_governorSuitorForgotSword);
        WordWrap(56, 0);
    }
#else
    g_textFormatter.SetText("'@RANK @PCNAME, I knew that your courage would not desert you. ",
                            rankIndex, g_playerName);
    g_textFormatter.AppendText("My jealous fiance awaits you by the fountain. ");
    g_textFormatter.AppendText("I pray no harm will come to you.'\n");
    g_textFormatter.AppendText(" Have no fear madam, I will deal with him quickly.\n");
    g_textFormatter.AppendText(" Oh darn, I forgot my sword.\n");
    WordWrap(56, 0);
#endif
    PlayTownSceneAnimation(DAUGHTER_ANIM_DUEL);
    g_pendingScreenFlash = s_governorBoxAnchor;
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
    const int choice = GovernorPackage3ECaptureSuitorBox(
        g_hudWidth / 8, s_governorDaughterTop, MESSAGE_BOX_NO_TIMEOUT, g_strBuffer,
        s_governorSuitorInvitationTestChoice);
#else
    const int choice = ShowGovernorBox(g_hudWidth / 8, s_governorDaughterTop, MESSAGE_BOX_NO_TIMEOUT);
#endif
    StopTownDialogSounds();
    return choice;
}

static bool HandleGovernorSuitorInvitationChoice(int choice)
{
    if (choice == SUITOR_CHOICE_FIGHT) {
        return false;
    }
    PlayTownSceneAnimation(DAUGHTER_ANIM_DUEL_REFUSED);
    g_strBuffer[0] = '\0';
    g_sceneEndsBoxWait = 1;
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
    GovernorPackage3ECaptureSuitorBox(
        g_hudWidth / 4, 16, s_governorWaitTimeout, g_strBuffer, 0);
#else
    ShowGovernorBox(g_hudWidth / 4, 16, s_governorWaitTimeout);
#endif
    StopTownDialogSounds();
    g_sceneEndsBoxWait = 0;
    return true;
}

#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
void GovernorPackage3ERecordSuitorPushTownScreenState();
#endif

static bool HandleGovernorSuitorDuelResult(int cityIndex, CityStats& stats, City& town,
                                           const DuelOutcome& outcome)
{
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
    GovernorPackage3ERecordFencingRestoreTownCamera();
    GovernorPackage3ERecordSuitorPushTownScreenState();
    GovernorPackage3ERecordFencingStartGovernorSounds();
    GovernorPackage3ERecordFencingMusic();
#else
    RestoreTownCamera();
    PushTownScreenState();
    StartGovernorSceneSounds(true);
    QueuePlayMusic(S2D_Carib_Town_GovMansion_Music, true, s_governorMusicFade, true, -1, -1, -1, NULL,
                   g_townMusicVariant);
#endif
    AddLogEvent(LE_PlayerDueledSuitor, cityIndex, 0, 0);
    if (outcome.wonLost != DO_Won) {
#ifdef PIRATES_MODERN
        TownUtf8Chain suitorLossText;
        const bool useUtf8 = g_textFormatter.m_language == LANGUAGE_RUSSIAN && !g_bTalkLikeAPirateDay;
        if (useUtf8) {
            BuildGovernorSuitorLossText(suitorLossText, RankWith(stats.nation));
            suitorLossText.Wrap(48, 0);
            suitorLossText.Publish();
        } else {
            g_textFormatter.SetText(s_governorSuitorLossOpening, RankWith(stats.nation), g_playerName);
            g_textFormatter.AppendText(s_governorSuitorLossFarewell);
            WordWrap(48, 0);
        }
#else
        g_textFormatter.SetText("'My my, @RANK @PCNAME, I trust you are not seriously injured. ",
                                RankWith(stats.nation), g_playerName);
        g_textFormatter.AppendText("Perhaps you would do well to meet my younger sister. Good bye.'\n");
        WordWrap(48, 0);
#endif
        PlayTownSceneAnimation(DAUGHTER_ANIM_DUEL);
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
        GovernorPackage3ECaptureSuitorBox(
            g_hudWidth / 8, s_governorDaughterTop, MESSAGE_BOX_NO_TIMEOUT, g_strBuffer, 0);
#else
        ShowGovernorBox(g_hudWidth / 8, s_governorDaughterTop, MESSAGE_BOX_NO_TIMEOUT);
#endif
        StopTownDialogSounds();
        town.romanceProgress = RP_None;
        town.totalDanceScore = 0;
        return true;
    }
    return false;
}

#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
void GovernorPackage3ERecordSuitorPopScreenState();
void GovernorPackage3ERecordSuitorLandscapeStreaming();
void GovernorPackage3ESetSuitorDuelResult(int result);
#endif

static bool RunGovernorSuitorDuel(int cityIndex, CityStats& stats, City& town, int beauty)
{
    const int choice = ShowGovernorSuitorInvitation(stats);
    if (HandleGovernorSuitorInvitationChoice(choice)) {
        return true;
    }

    PlayTownSceneAnimation(DAUGHTER_ANIM_DUEL_ACCEPTED);
    g_strBuffer[0] = '\0';
    g_sceneEndsBoxWait = 1;
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
    GovernorPackage3ECaptureSuitorBox(
        g_hudWidth / 4, 16, s_governorWaitTimeout, g_strBuffer, 0);
#else
    ShowGovernorBox(g_hudWidth / 4, 16, s_governorWaitTimeout);
#endif
    StopTownDialogSounds();
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
    GovernorPackage3ERecordSuitorPopScreenState();
#else
    PopScreenState();
#endif
    g_sceneEndsBoxWait = 0;
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
    GovernorPackage3ERecordSuitorLandscapeStreaming();
    GovernorPackage3ERecordFencingStopMansionSounds(true);
    GovernorPackage3ERecordFencingPopCamera();
#else
    g_pLandscapeManager->m_framesSinceStreaming = s_governorLandscapeStreamingInterval;
    StopMansionSounds(true);
    PopCamera();
#endif
#ifdef PIRATES_MODERN
    const bool useUtf8DuelLabel =
        g_textFormatter.m_language == LANGUAGE_RUSSIAN && !g_bTalkLikeAPirateDay;
    if (useUtf8DuelLabel) {
        TownUtf8Chain fianceDuelLabel;
        const char* labelSource = "Fiance";
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
        if (s_governorSuitorDuelLabelTestFailure == 1) {
            labelSource = "\xC0"; // Exercise only O69's original SetText fallback.
        }
#endif
        fianceDuelLabel.SetLiteral(labelSource, [] { g_textFormatter.SetText("Fiance"); });
        fianceDuelLabel.Publish();
    } else {
        g_textFormatter.SetText("Fiance");
    }
#else
    g_textFormatter.SetText("Fiance");
#endif
    DuelOutcome result;
    DuelOutcome outcome =
        *Duel(DST_GardenFountain, &result, s_governorDuelNoCrew, s_governorDuelPlayerLevel, s_governorDuelNoCrew,
              s_fianceBaseLevel + beauty, stats.nation, V_None, s_governorDuelNoPirateCaptain, NULL, NULL);
    if (HandleGovernorSuitorDuelResult(cityIndex, stats, town, outcome)) {
        return true;
    }
    town.romanceProgress++;
    town.playerFavor++;
    return false;
}

#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
bool GovernorTestRunSuitorDuel(int cityIndex, int choice, int duelResult,
                                int invitationFailure, int lossFailure, int labelFailure)
{
    s_governorSuitorInvitationTestChoice = choice;
    s_governorSuitorInvitationTestFailure = invitationFailure;
    s_governorSuitorLossTestFailure = lossFailure;
    s_governorSuitorDuelLabelTestFailure = labelFailure;
    GovernorPackage3ESetSuitorDuelResult(duelResult);
    const bool shouldLeave = RunGovernorSuitorDuel(
        cityIndex, g_cityStats[cityIndex], g_cities[cityIndex],
        g_cities[cityIndex].daughterBeauty % 4);
    s_governorSuitorInvitationTestFailure = 0;
    s_governorSuitorLossTestFailure = 0;
    s_governorSuitorDuelLabelTestFailure = 0;
    return shouldLeave;
}
#endif




static const char s_governorRescuedDaughterOpening[] =
    "'Father, brave @RANK @PCNAME has rescued me from the evil Colonel Mendoza!'\n";
static const char s_governorLostCityStoryOpening[] =
    "'I have an amazing story to tell you, my love. ";
static const char s_governorLostCityMapPiece[] =
    "While held captive I managed to obtain this piece of a map to the legendary lost "
    "city of the @LOSTCITY! ";
static const char s_governorLostCityStoryEnding[] =
    "I will trust it to you for safekeeping.'\n";
static const char s_governorRingRequest[] =
    "'Father, I have much to tell you. However, I believe when @RANK @PCNAME returns he will "
    "have a very important question to ask you!'\n";
static const char s_governorOrdinaryGreeting[] =
    "My dear @RANK @PCNAME, please come in...\n";

#ifdef PIRATES_MODERN
static bool GovernorOpeningUsesUtf8()
{
    return g_textFormatter.m_language == LANGUAGE_RUSSIAN && !g_bTalkLikeAPirateDay;
}

static TownUtf8Chain::Argument GovernorLostCityArgument(int index)
{
    // [LOSTCITY] in the production Russian text.ini has exactly four __VAR entries.
    if (index < 0 || index >= 4) {
        return {};
    }
    return TownUtf8Chain::Argument::ListIndex(static_cast<std::size_t>(index));
}
#endif

// O01, O05 and O06 own separate SetText/WordWrap/publication boundaries. Their
// fallback callbacks capture immutable formatter arguments and never repeat
// gameplay or presentation actions.
static void FormatGovernorOpeningRankNameMessage(const char* source, int rankIndex,
                                                 int width, int operation)
{
    const int rankSnapshot = rankIndex;
    const NameRecord nameSnapshot = g_playerName;
#ifdef PIRATES_MODERN
    if (GovernorOpeningUsesUtf8()) {
        TownUtf8Chain text;
        TownUtf8Chain::Argument rank = GovernorRankArgument(rankSnapshot);
        TownUtf8Chain::Argument playerName = TownUtf8Chain::Argument::Name(nameSnapshot);
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
        const int operationFailure = operation == 1 ? GOV_OPEN_FAIL_O01 :
                                     operation == 5 ? GOV_OPEN_FAIL_O05 : GOV_OPEN_FAIL_O06;
        if (s_governorOpeningTestFailure == operationFailure) {
            // A mismatched token kind forces the complete selected message onto its legacy callback.
            playerName = TownUtf8Chain::Argument::Number(0);
        }
#endif
        text.SetTokens(source, {rank, playerName}, [source, rankSnapshot, nameSnapshot] {
            g_textFormatter.SetText(source, rankSnapshot, nameSnapshot);
        });
        text.Wrap(width, 0);
        text.Publish();
        return;
    }
#endif
    // Preserve OnTextFormatted for non-Russian locales and Russian Pirate Day.
    g_textFormatter.SetText(source, rankSnapshot, nameSnapshot);
    WordWrap(width, 0);
}

// C01 is one atomic O02/O03/O04 chain. Each source fragment is looked up
// independently; failure anywhere discards the complete staged text and replays
// only these three formatter operations plus the original wrap.
static void FormatGovernorLostCityStory(int lostCityIndex)
{
    const int lostCitySnapshot = lostCityIndex;
#ifdef PIRATES_MODERN
    if (GovernorOpeningUsesUtf8()) {
        TownUtf8Chain text;
        const char* openingSource = s_governorLostCityStoryOpening;
        const char* mapPieceSource = s_governorLostCityMapPiece;
        const char* endingSource = s_governorLostCityStoryEnding;
        TownUtf8Chain::Argument lostCity = GovernorLostCityArgument(lostCitySnapshot);
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
        if (s_governorOpeningTestFailure == GOV_OPEN_FAIL_C01_FIRST) {
            openingSource = "\xC0";
        } else if (s_governorOpeningTestFailure == GOV_OPEN_FAIL_C01_MIDDLE) {
            lostCity = TownUtf8Chain::Argument::Number(lostCitySnapshot);
        } else if (s_governorOpeningTestFailure == GOV_OPEN_FAIL_C01_LAST) {
            endingSource = "\xC0";
        }
#endif
        text.SetLiteral(openingSource, [] {
            g_textFormatter.SetText(s_governorLostCityStoryOpening);
        });
        text.AppendTokens(mapPieceSource, {lostCity}, [lostCitySnapshot] {
            g_textFormatter.AppendText(s_governorLostCityMapPiece, lostCitySnapshot);
        });
        text.AppendLiteral(endingSource, [] {
            g_textFormatter.AppendText(s_governorLostCityStoryEnding);
        });
        text.Wrap(56, 0);
        text.Publish();
        return;
    }
#endif
    g_textFormatter.SetText(s_governorLostCityStoryOpening);
    g_textFormatter.AppendText(s_governorLostCityMapPiece, lostCitySnapshot);
    g_textFormatter.AppendText(s_governorLostCityStoryEnding);
    WordWrap(56, 0);
}

static const char s_governorEstateGrantText[] =
    "I am also pleased to grant you an estate of @NUM acres on the outskirts of town.\n";
static const char s_governorEstateIncreaseText[] =
    "I am happy to increase the size of your estate by @NUM acres.\n";

static void GrantGovernorEstate(CityStats& stats, City& town, int standing)
{
    if (standing > 0) {
        const bool firstEstate = town.playerEstate == 0;
        const int messageId = firstEstate ? 34 : 35;
        const char* source = firstEstate ? s_governorEstateGrantText : s_governorEstateIncreaseText;
        const int acres = standing * s_governorAcresPerFavor;
#ifdef PIRATES_MODERN
        const bool useUtf8 = g_textFormatter.m_language == LANGUAGE_RUSSIAN && !g_bTalkLikeAPirateDay;
        if (useUtf8) {
            TownUtf8Chain text;
            TownUtf8Chain::Argument acreage = TownUtf8Chain::Argument::Number(acres);
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
            if (s_governorEstateTestFailure == 1) {
                acreage = TownUtf8Chain::Argument::ListIndex(0);
            }
#endif
            text.SetTokens(source, {acreage}, [source, acres, messageId] {
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
                ++s_governorEstateLegacySetCalls;
                s_governorEstateLastLegacyMessage = messageId;
#endif
                g_textFormatter.SetText(source, acres);
            });
            // Publish at the original SetText position. On failure, only the selected
            // legacy SetText runs here, before any estate/gameplay/UI side effects.
            text.Publish();
        } else {
            // Keep OnTextFormatted behavior for every non-Russian locale and Pirate Day.
            g_textFormatter.SetText(source, acres);
        }
#else
        g_textFormatter.SetText(source, acres);
#endif
        town.playerEstate += standing;
        PlayTownSceneAnimation(GOVERNOR_ANIM_AT_PEACE);
        WordWrap(48, 0);
        g_pendingScreenFlash = s_governorBoxAnchor;
        ShowGovernorBox(g_hudWidth / 12, g_hudHeight / 16, MESSAGE_BOX_NO_TIMEOUT);
#ifdef PIRATES_BUGFIX
        // Every other box of the visit stops the dialog sounds it started; this one left them playing.
        StopTownDialogSounds();
#endif
        g_player.favorWithNations[stats.nation] -= standing;
    }
}

#ifdef PIRATES_MODERN
static void ResetGovernorFavorAfterPromotion(CityStats& stats, bool promoted)
{
    // ResetFavorOnPromotion: the estate has taken what was over the requirement; the promotion spends the rest. The
    // favour is a running total (each rank's requirement includes the ones before), so taking the requirement away
    // instead would leave minus the town's favour: a price on the head for a promotion.
    if (g_bResetFavorOnPromotion && promoted && g_player.favorWithNations[stats.nation] > 0) {
        g_player.favorWithNations[stats.nation] = 0;
    }
}
#endif

#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
void GovernorTestRunEstateGrant(int cityIndex, int standing, bool promoted, int failOperation)
{
    s_governorEstateTestFailure = failOperation;
    s_governorEstateTestCapture = true;
    GrantGovernorEstate(g_cityStats[cityIndex], g_cities[cityIndex], standing);
    s_governorEstateTestCapture = false;
#ifdef PIRATES_MODERN
    ResetGovernorFavorAfterPromotion(g_cityStats[cityIndex], promoted);
#endif
    s_governorEstateTestFailure = 0;
}

void GovernorTestSetResetFavorOnPromotion(bool enabled)
{
#ifdef PIRATES_MODERN
    g_bResetFavorOnPromotion = enabled;
#else
    (void)enabled;
#endif
}

int GovernorTestEstateLegacySetCalls()
{
    return s_governorEstateLegacySetCalls;
}

int GovernorTestEstateLastLegacyMessage()
{
    return s_governorEstateLastLegacyMessage;
}


bool GovernorTestRunSpeakToLeader(int cityIndex, int failOperation, bool stopAfterGreeting)
{
    // This seam only installs deterministic observations/failure injection. All
    // branch conditions, message calls, gameplay actions and cleanup run in the
    // production SpeakToLeader implementation below.
    s_governorOpeningTestFailure = failOperation;
    s_governorOpeningTestStopAfterGreeting = stopAfterGreeting;
    s_governorOpeningTestCapture = true;
    SpeakToLeader(cityIndex);
    s_governorOpeningTestCapture = false;
    s_governorOpeningTestStopAfterGreeting = false;
    s_governorOpeningTestFailure = 0;
    return true;
}

bool GovernorTestRunSpeakToLeaderEventSummaries(int cityIndex, int failOperation)
{
    s_governorEventSummaryTestFailure = failOperation;
    s_governorEventSummaryTestStopAfterSummaries = true;
    s_governorEventSummaryTestCountingBoxes = false;
    s_governorEventSummaryTestBoxCount = 0;
    s_governorEventSummaryTestWrapCount = 0;
    s_governorEventSummaryTestBuffer[0] = '\0';
    s_governorEventSummaryRawBuffer[0] = '\0';
    s_governorOpeningTestCapture = true;
    SpeakToLeader(cityIndex);
    s_governorOpeningTestCapture = false;
    s_governorEventSummaryTestCountingBoxes = false;
    s_governorEventSummaryTestStopAfterSummaries = false;
    s_governorEventSummaryTestFailure = GOV_SUMMARY_FAIL_NONE;
    return true;
}

bool GovernorTestRunSpeakToLeaderPledge(int cityIndex, int choice, int failure)
{
    s_governorPledgeTestChoice = choice;
    s_governorPledgeTestFailure = failure;
    s_governorPledgeTestStopAfterPledge = true;
    s_governorPledgeTestExpectBox = false;
    s_governorPledgeTestBoxCount = 0;
    s_governorPledgeTestWrapCount = 0;
    s_governorPledgeTestLegacyReplayCalls = 0;
    s_governorPledgeTestDirectLegacySetCalls = 0;
    s_governorPledgeTestBuffer[0] = '\0';
    s_governorOpeningTestCapture = true;
    SpeakToLeader(cityIndex);
    s_governorOpeningTestCapture = false;
    s_governorPledgeTestStopAfterPledge = false;
    s_governorPledgeTestExpectBox = false;
    s_governorPledgeTestChoice = 1;
    s_governorPledgeTestFailure = 0;
    return true;
}

bool GovernorTestRunSpeakToLeaderProposal(int cityIndex, int choice, int failure)
{
    s_governorProposalTestChoice = choice;
    s_governorProposalTestFailure = failure;
    s_governorProposalTestExpectPrompt = false;
    s_governorProposalTestExpectReply = false;
    s_governorProposalTestPromptBoxCount=0; s_governorProposalTestReplyBoxCount=0;
    s_governorProposalTestPromptWrapCount=0; s_governorProposalTestReplyWrapCount=0;
    s_governorProposalTestPromptReplayCalls=0; s_governorProposalTestReplyReplayCalls=0;
    s_governorProposalTestPromptDirectSetCalls = 0;
    s_governorProposalTestReplyDirectSetCalls = 0;
    s_governorProposalTestWeddingMusicCalls = 0;
    s_governorProposalTestPromptBuffer[0] = '\0';
    s_governorProposalTestReplyBuffer[0] = '\0';
    s_governorOpeningTestCapture = true;
    SpeakToLeader(cityIndex);
    s_governorOpeningTestCapture = false;
    s_governorProposalTestExpectPrompt = false;
    s_governorProposalTestExpectReply = false;
    s_governorProposalTestChoice = PROPOSAL_CHOICE_ASK;
    s_governorProposalTestFailure = 0;
    return true;
}
const char* GovernorTestProposalPromptBuffer(){return s_governorProposalTestPromptBuffer;}
const char* GovernorTestProposalReplyBuffer(){return s_governorProposalTestReplyBuffer;}
int GovernorTestProposalPromptBoxCount(){return s_governorProposalTestPromptBoxCount;}
int GovernorTestProposalReplyBoxCount(){return s_governorProposalTestReplyBoxCount;}
int GovernorTestProposalPromptWrapCount(){return s_governorProposalTestPromptWrapCount;}
int GovernorTestProposalReplyWrapCount(){return s_governorProposalTestReplyWrapCount;}
int GovernorTestProposalPromptReplayCalls(){return s_governorProposalTestPromptReplayCalls;}
int GovernorTestProposalReplyReplayCalls(){return s_governorProposalTestReplyReplayCalls;}
int GovernorTestProposalPromptDirectSetCalls(){return s_governorProposalTestPromptDirectSetCalls;}
int GovernorTestProposalReplyDirectSetCalls(){return s_governorProposalTestReplyDirectSetCalls;}
int GovernorTestProposalWeddingMusicCalls(){return s_governorProposalTestWeddingMusicCalls;}

const char* GovernorTestPledgeBuffer()
{
    return s_governorPledgeTestBuffer;
}

int GovernorTestPledgeBoxCount()
{
    return s_governorPledgeTestBoxCount;
}

int GovernorTestPledgeWrapCount()
{
    return s_governorPledgeTestWrapCount;
}

int GovernorTestPledgeLegacyReplayCalls()
{
    return s_governorPledgeTestLegacyReplayCalls;
}

int GovernorTestPledgeDirectLegacySetCalls()
{
    return s_governorPledgeTestDirectLegacySetCalls;
}

const char* GovernorTestEventSummaryBuffer()
{
    return s_governorEventSummaryTestBuffer;
}

const char* GovernorTestEventSummaryRawBuffer()
{
    return s_governorEventSummaryRawBuffer;
}

int GovernorTestEventSummaryBoxCount()
{
    return s_governorEventSummaryTestBoxCount;
}

int GovernorTestEventSummaryWrapCount()
{
    return s_governorEventSummaryTestWrapCount;
}

#endif


// Governor's nearest-enemy notice and the separate map-route label (O37/O38/O39).
static const char s_governorNearestEnemyShortNotice[] =
    "As this map will show, the nearest enemy city is the @NATIONALITY city of @CITYNAME, "
    "which lies a short distance to the @DIRECTION.\n";
static const char s_governorNearestEnemyLongNotice[] =
    "As this map will show, the nearest enemy city is the @NATIONALITY city of @CITYNAME, "
    "which lies a long distance to the @DIRECTION.\n";
static const char s_governorNearestEnemyRouteLabel[] = "Nearest Enemy City: @CITYNAME";

#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
static int s_governorNearestEnemyTestFailure = 0;
int GovernorPackage3ECaptureNearestEnemyBox(int x, int y, unsigned int timeoutMs, const char* text);
void GovernorPackage3ECaptureCityRoute(const char* label, int fromCity, int toCity);
void GovernorPackage3ERecordNearestEnemySleep(int milliseconds);
void GovernorPackage3ERecordNearestEnemyFlushInput();
#endif

static void FormatGovernorNearestEnemyNotice(bool shortDistance, int nationalityIndex,
                                             const NameRecord& cityName, int direction)
{
    const char* source = shortDistance
        ? s_governorNearestEnemyShortNotice
        : s_governorNearestEnemyLongNotice;

#ifdef PIRATES_MODERN
    if (g_textFormatter.m_language == LANGUAGE_RUSSIAN && !g_bTalkLikeAPirateDay) {
        TownUtf8Chain::Argument nationality = GovernorNationalityArgument(nationalityIndex);
        const TownUtf8Chain::Argument name = TownUtf8Chain::Argument::Name(cityName);
        TownUtf8Chain::Argument directionArgument = GovernorDirectionArgument(direction);
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
        if (s_governorNearestEnemyTestFailure == 1) {
            // Fail only O37/O38 staging; its legacy replay inputs remain untouched.
            nationality = TownUtf8Chain::Argument::Number(nationalityIndex);
        }
#endif
        TownUtf8Chain notice;
        notice.SetTokens(source, {nationality, name, directionArgument},
                         [source, nationalityIndex, &cityName, direction] {
                             g_textFormatter.SetText(source, nationalityIndex, cityName, direction);
                         });
        notice.Wrap(48, 0);
        notice.Publish();
        return;
    }
#endif

    // Non-Russian, Pirate-Day and Matching builds retain the original SetText / WordWrap path.
    g_textFormatter.SetText(source, nationalityIndex, cityName, direction);
    WordWrap(48, 0);
}

static void FormatGovernorNearestEnemyRouteLabel(const NameRecord& cityName)
{
#ifdef PIRATES_MODERN
    if (g_textFormatter.m_language == LANGUAGE_RUSSIAN && !g_bTalkLikeAPirateDay) {
        TownUtf8Chain::Argument name = TownUtf8Chain::Argument::Name(cityName);
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
        if (s_governorNearestEnemyTestFailure == 2) {
            // Fail only O39 staging; the notice above is already published and is not replayed.
            name = TownUtf8Chain::Argument::Number(0);
        }
#endif
        TownUtf8Chain routeLabel;
        routeLabel.SetTokens(s_governorNearestEnemyRouteLabel, {name}, [&cityName] {
            g_textFormatter.SetText(s_governorNearestEnemyRouteLabel, cityName);
        });
        routeLabel.Publish();
        return;
    }
#endif

    g_textFormatter.SetText(s_governorNearestEnemyRouteLabel, cityName);
}

template <typename GetDistance, typename GetRelation>
static void SelectGovernorNearestEnemy(int cityIndex, eNation nation,
                                       int& enemyCity, int& enemyDistance,
                                       GetDistance getDistance, GetRelation getRelation)
{
    // Preserve the original scan, strict closer-than comparison, and predicate order exactly.
    enemyCity = -1;
    enemyDistance = ANY_DISTANCE;
    for (int other = 0; other < MAJOR_CITY_COUNT; ++other) {
        if (!(g_cityStats[other].flags & (CF_Invisible | CF_NoHarbour))) {
            int distance = getDistance(cityIndex, other);
            if (distance < enemyDistance && getRelation(nation, g_cityStats[other].nation) == WP_War &&
                (g_cityStats[other].flags & CF_HasPort)) {
                enemyCity = other;
                enemyDistance = distance;
            }
        }
    }
}

static void ShowGovernorNearestEnemyMapNotice(int cityIndex, int enemyCity, int enemyDistance)
{
    PlayTownSceneAnimation(GOVERNOR_ANIM_MAP);
    const CityStats& town = g_cityStats[cityIndex];
    const CityStats& enemy = g_cityStats[enemyCity];
    const int direction = GetDirectionFromVector(enemy.xPosLo - town.xPosLo, enemy.yPosLo - town.yPosLo);

    FormatGovernorNearestEnemyNotice(
        enemyDistance < s_governorShortDistance, static_cast<int>(enemy.nation),
        g_cityNames[enemyCity], direction);

#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
    GovernorPackage3ECaptureNearestEnemyBox(
        g_hudWidth / 12, g_hudHeight / 16, MESSAGE_BOX_NO_TIMEOUT, g_strBuffer);
#else
    ShowGovernorBox(g_hudWidth / 12, g_hudHeight / 16, MESSAGE_BOX_NO_TIMEOUT);
#endif
    StopTownDialogSounds();

    // O39 is a route title, not a governor message box. Publish it only after the notice box is closed.
    FormatGovernorNearestEnemyRouteLabel(g_cityNames[enemyCity]);
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
    GovernorPackage3ECaptureCityRoute(g_strBuffer, cityIndex, enemyCity);
    GovernorPackage3ERecordNearestEnemySleep(s_governorMapWaitMs);
    GovernorPackage3ERecordNearestEnemyFlushInput();
#else
    ShowCityRouteOnMap(g_strBuffer, cityIndex, enemyCity);
    Sleep(s_governorMapWaitMs);
    FlushInput();
#endif
}

#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
bool GovernorTestRunNearestEnemyMap(int cityIndex, const int* distances,
                                    const unsigned char* atWarByNation, int failOperation,
                                    int* selectedCity, int* selectedDistance)
{
    s_governorNearestEnemyTestFailure = failOperation;
    CityStats& stats = g_cityStats[cityIndex];
    int enemyCity = -1;
    int enemyDistance = ANY_DISTANCE;
    SelectGovernorNearestEnemy(
        cityIndex, static_cast<eNation>(stats.nation), enemyCity, enemyDistance,
        [distances](int, int other) { return distances[other]; },
        [atWarByNation](eNation, char other) {
            return atWarByNation[static_cast<int>(other)] ? WP_War : WP_Neutral;
        });
    if (selectedCity != nullptr) {
        *selectedCity = enemyCity;
    }
    if (selectedDistance != nullptr) {
        *selectedDistance = enemyDistance;
    }

    const bool showMap = enemyCity != -1 &&
                         RankWith(stats.nation) == R_LetterOfMarque &&
                         enemyDistance < s_governorMapReach;
    if (showMap) {
        ShowGovernorNearestEnemyMapNotice(cityIndex, enemyCity, enemyDistance);
    }
    s_governorNearestEnemyTestFailure = 0;
    return showMap;
}
#endif


// Governor daughter proposal, O72 and O73. Each message is an independent UTF-8 transaction.
static const char s_governorProposalPrompt[] =
    "'@RANK @PCNAME, I believe you have a very important question to ask my father...'\n Sir, "
    "I ask for your daughter's hand in marriage.\n Sorry, got to run.\n";
static const char s_governorProposalAcceptedReply[] =
    "'Oh @RANK @PCNAME, I am the luckiest woman in the Western Hemisphere!'\n";

static void ShowGovernorProposalPrompt(int rankSnapshot, const NameRecord& playerNameSnapshot)
{
#ifdef PIRATES_MODERN
    const bool useUtf8 =
        g_textFormatter.m_language == LANGUAGE_RUSSIAN && !g_bTalkLikeAPirateDay;
    if (useUtf8) {
        TownUtf8Chain text;
        const char* source = s_governorProposalPrompt;
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
        if (s_governorProposalTestFailure == 1) {
            source = "\xC0";
        }
#endif
        const TownUtf8Chain::Argument rankArgument = GovernorRankArgument(rankSnapshot);
        const TownUtf8Chain::Argument playerNameArgument{
            Utf8FormatName::TryCreate(playerNameSnapshot)
        };
        text.SetTokens(source, {rankArgument, playerNameArgument},
                       [rankSnapshot, playerNameSnapshot] {
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
                           ++s_governorProposalTestPromptReplayCalls;
#endif
                           g_textFormatter.SetText(s_governorProposalPrompt,
                                                   rankSnapshot, playerNameSnapshot);
                       });
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
        ++s_governorProposalTestPromptWrapCount;
#endif
        text.Wrap(48, 0);
        text.Publish();
        return;
    }
#endif
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
    ++s_governorProposalTestPromptDirectSetCalls;
    ++s_governorProposalTestPromptWrapCount;
#endif
    g_textFormatter.SetText(s_governorProposalPrompt, rankSnapshot, playerNameSnapshot);
    WordWrap(48, 0);
}

static void ShowGovernorProposalAcceptedReply(int rankSnapshot, const NameRecord& playerNameSnapshot)
{
#ifdef PIRATES_MODERN
    const bool useUtf8 =
        g_textFormatter.m_language == LANGUAGE_RUSSIAN && !g_bTalkLikeAPirateDay;
    if (useUtf8) {
        TownUtf8Chain text;
        const char* source = s_governorProposalAcceptedReply;
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
        if (s_governorProposalTestFailure == 2) {
            source = "\xC0";
        }
#endif
        const TownUtf8Chain::Argument rankArgument = GovernorRankArgument(rankSnapshot);
        const TownUtf8Chain::Argument playerNameArgument{
            Utf8FormatName::TryCreate(playerNameSnapshot)
        };
        text.SetTokens(source, {rankArgument, playerNameArgument},
                       [rankSnapshot, playerNameSnapshot] {
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
                           ++s_governorProposalTestReplyReplayCalls;
#endif
                           g_textFormatter.SetText(s_governorProposalAcceptedReply,
                                                   rankSnapshot, playerNameSnapshot);
                       });
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
        ++s_governorProposalTestReplyWrapCount;
#endif
        text.Wrap(48, 0);
        text.Publish();
        return;
    }
#endif
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
    ++s_governorProposalTestReplyDirectSetCalls;
    ++s_governorProposalTestReplyWrapCount;
#endif
    g_textFormatter.SetText(s_governorProposalAcceptedReply, rankSnapshot, playerNameSnapshot);
    WordWrap(48, 0);
}

static const char s_governorWeddingPronouncement[] =
    "'I now pronounce you man and wife - you may kiss the bride.'\n";

#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
static int s_governorWeddingPronouncementTestFailure = 0;
#endif

static void SetGovernorWeddingPronouncement()
{
#ifdef PIRATES_MODERN
    const bool useUtf8 =
        g_textFormatter.m_language == LANGUAGE_RUSSIAN && !g_bTalkLikeAPirateDay;
    if (useUtf8) {
        TownUtf8Chain weddingText;
        const char* source = s_governorWeddingPronouncement;
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
        if (s_governorWeddingPronouncementTestFailure == 1) {
            source = "\xC0"; // Exercise O74's complete legacy SetText + WordWrap fallback.
        }
#endif
        weddingText.SetLiteral(source, [] {
            g_textFormatter.SetText(s_governorWeddingPronouncement);
        });
        weddingText.Wrap(40, 0);
        weddingText.Publish();
    } else {
        g_textFormatter.SetText(s_governorWeddingPronouncement);
        WordWrap(40, 0);
    }
#else
    g_textFormatter.SetText(s_governorWeddingPronouncement);
    WordWrap(40, 0);
#endif
}

#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
bool GovernorTestRunWeddingPronouncement(int failure)
{
    s_governorWeddingPronouncementTestFailure = failure;
    SetGovernorWeddingPronouncement();
    s_governorWeddingPronouncementTestFailure = 0;
    return true;
}
#endif



// Governor diplomatic delivery offer, C12/C13 (O77-O82). Gameplay selection and
// SpawnDeliveryMission stay in SpeakToLeader; this helper owns text formatting only.
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
static int s_governorDiplomaticMissionTestFailure = 0;
static int s_governorDiplomaticMissionTestLegacyReplayCalls = 0;
static int s_governorDiplomaticMissionTestGetShipNameCalls = 0;
#endif

static void BuildGovernorDiplomaticMissionText(Mission& mission, int recipient, int target,
                                                int shipIndex, bool peaceProposal)
{
    // SpawnDeliveryMission has already called GetShipName exactly once. Snapshot
    // its result and every other formatter input before staging any text.
    const int recipientSnapshot = recipient;
    const int shipTypeSnapshot = static_cast<int>(g_ships[shipIndex].type);
    const NameRecord shipNameSnapshot = g_sTmpShipName;
    const NameRecord cityNameSnapshot = g_cityNames[target];
    const char* prefix = peaceProposal
        ? "The King has ordered me to dispatch an offer of peace to the @NATIONALITY city of @CITYNAME."
        : "The King has ordered me to dispatch an ultimatum to the @NATIONALITY city of @CITYNAME which will surely lead to war with @NATION.";
    const char* shipFragment = peaceProposal
        ? " The offer will be carried by the @SHIPTYPE '@SHIPNAME'."
        : " The ultimatum will be carried by the @SHIPTYPE '@SHIPNAME'.";

#ifdef PIRATES_MODERN
    if (g_textFormatter.m_language == LANGUAGE_RUSSIAN && !g_bTalkLikeAPirateDay) {
        TownUtf8Chain text;
        TownUtf8Chain::Argument nationalityArgument =
            TownUtf8Chain::Argument::ListIndex(static_cast<std::size_t>(recipientSnapshot));
        TownUtf8Chain::Argument cityArgument = TownUtf8Chain::Argument::Name(cityNameSnapshot);
        TownUtf8Chain::Argument nationArgument =
            TownUtf8Chain::Argument::ListIndex(static_cast<std::size_t>(recipientSnapshot));
        TownUtf8Chain::Argument shipTypeArgument =
            TownUtf8Chain::Argument::ListIndex(static_cast<std::size_t>(shipTypeSnapshot));
        TownUtf8Chain::Argument shipNameArgument = TownUtf8Chain::Argument::Name(shipNameSnapshot);
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
        if (s_governorDiplomaticMissionTestFailure == 1) {
            nationalityArgument = TownUtf8Chain::Argument::Number(recipientSnapshot);
        } else if (s_governorDiplomaticMissionTestFailure == 2) {
            shipNameArgument = TownUtf8Chain::Argument::Number(shipTypeSnapshot);
        }
        const char* prefixSource = s_governorDiplomaticMissionTestFailure == 1 ? "\xC0" : prefix;
        const char* shipSource = s_governorDiplomaticMissionTestFailure == 2 ? "\xC0" : shipFragment;
        const char* arrivalSource = s_governorDiplomaticMissionTestFailure == 3 ? "\xC0"
            : " Please insure that this vessel arrives safely at it's destination.\n";
        const char* choicesSource = s_governorDiplomaticMissionTestFailure == 4 ? "\xC0"
            : " I will escort it personally.\n I doubt an escort is necessary.\n";
#else
        const char* prefixSource = prefix;
        const char* shipSource = shipFragment;
        const char* arrivalSource = " Please insure that this vessel arrives safely at it's destination.\n";
        const char* choicesSource = " I will escort it personally.\n I doubt an escort is necessary.\n";
#endif
        if (peaceProposal) {
            text.SetTokens(prefixSource, {nationalityArgument, cityArgument},
                           [recipientSnapshot, cityNameSnapshot] {
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
                               ++s_governorDiplomaticMissionTestLegacyReplayCalls;
#endif
                               g_textFormatter.SetText(
                                   "The King has ordered me to dispatch an offer of peace to the @NATIONALITY city of @CITYNAME.",
                                   recipientSnapshot, cityNameSnapshot);
                           });
        } else {
            text.SetTokens(prefixSource, {nationalityArgument, cityArgument, nationArgument},
                           [recipientSnapshot, cityNameSnapshot] {
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
                               ++s_governorDiplomaticMissionTestLegacyReplayCalls;
#endif
                               g_textFormatter.SetText(
                                   "The King has ordered me to dispatch an ultimatum to the @NATIONALITY city of @CITYNAME which will surely lead to war with @NATION.",
                                   recipientSnapshot, cityNameSnapshot, recipientSnapshot);
                           });
        }
        text.AppendTokens(shipSource, {shipTypeArgument, shipNameArgument},
                          [shipTypeSnapshot, shipNameSnapshot, peaceProposal] {
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
                              ++s_governorDiplomaticMissionTestLegacyReplayCalls;
#endif
                              if (peaceProposal) {
                                  g_textFormatter.AppendText(
                                      " The offer will be carried by the @SHIPTYPE '@SHIPNAME'.",
                                      shipTypeSnapshot, shipNameSnapshot);
                              } else {
                                  g_textFormatter.AppendText(
                                      " The ultimatum will be carried by the @SHIPTYPE '@SHIPNAME'.",
                                      shipTypeSnapshot, shipNameSnapshot);
                              }
                          });

        // Keep the mission-type mutation at its original point between O78/O80 and O81.
        mission.detailedType = peaceProposal ? MT_DeliverPeaceProposal : MT_DeliverUltimatum;

        text.AppendLiteral(arrivalSource, [] {
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
            ++s_governorDiplomaticMissionTestLegacyReplayCalls;
#endif
            g_textFormatter.AppendText(" Please insure that this vessel arrives safely at it's destination.\n");
        });
        text.AppendLiteral(choicesSource, [] {
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
            ++s_governorDiplomaticMissionTestLegacyReplayCalls;
#endif
            g_textFormatter.AppendText(" I will escort it personally.\n I doubt an escort is necessary.\n");
        });
        text.Wrap(58, 0);
        text.Publish();
        return;
    }
#endif

    if (peaceProposal) {
        g_textFormatter.SetText(
            "The King has ordered me to dispatch an offer of peace to the @NATIONALITY city of @CITYNAME.",
            recipientSnapshot, cityNameSnapshot);
        g_textFormatter.AppendText(
            " The offer will be carried by the @SHIPTYPE '@SHIPNAME'.",
            shipTypeSnapshot, shipNameSnapshot);
    } else {
        g_textFormatter.SetText(
            "The King has ordered me to dispatch an ultimatum to the @NATIONALITY city of @CITYNAME which will surely lead to war with @NATION.",
            recipientSnapshot, cityNameSnapshot, recipientSnapshot);
        g_textFormatter.AppendText(
            " The ultimatum will be carried by the @SHIPTYPE '@SHIPNAME'.",
            shipTypeSnapshot, shipNameSnapshot);
    }
    mission.detailedType = peaceProposal ? MT_DeliverPeaceProposal : MT_DeliverUltimatum;
    g_textFormatter.AppendText(" Please insure that this vessel arrives safely at it's destination.\n");
    g_textFormatter.AppendText(" I will escort it personally.\n I doubt an escort is necessary.\n");
    WordWrap(58, 0);
}

#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
int GovernorTestBuildDiplomaticMissionText(int peaceProposal, int failure)
{
    const int target = 1;
    const eMissionType missionType = peaceProposal ? MT_DeliverPeaceProposal : MT_DeliverUltimatum;
    s_governorDiplomaticMissionTestFailure = failure;
    s_governorDiplomaticMissionTestLegacyReplayCalls = 0;
    s_governorDiplomaticMissionTestGetShipNameCalls = 0;
    const int missionIndex = SpawnDeliveryMission(0, target, ST_MailRunner, NAT_None, missionType);
    if (missionIndex == -1) {
        s_governorDiplomaticMissionTestFailure = 0;
        return -1;
    }
    ++s_governorDiplomaticMissionTestGetShipNameCalls; // SpawnDeliveryMission performs the single carrier-name lookup.
    BuildGovernorDiplomaticMissionText(g_missions[missionIndex], NAT_English,
                                       target, g_missions[missionIndex].ship, peaceProposal != 0);
    s_governorDiplomaticMissionTestFailure = 0;
    return g_missions[missionIndex].detailedType;
}
int GovernorTestDiplomaticMissionLegacyReplayCalls()
{
    return s_governorDiplomaticMissionTestLegacyReplayCalls;
}
int GovernorTestDiplomaticMissionGetShipNameCalls()
{
    return s_governorDiplomaticMissionTestGetShipNameCalls;
}
#endif

void SpeakToLeader(int cityIndex)
{
    ForgetSound2D(&g_governorSpeech);
    CityStats& stats = g_cityStats[cityIndex];
    City& town = g_cities[cityIndex];
    if (stats.type == CT_PirateHaven) {
        SpeakToPirateCaptain(cityIndex);
        return;
    }
    if (stats.type == CT_Settlement) {
        SpeakToMayor(cityIndex);
        return;
    }
    if (stats.nation == NAT_Jesuit) {
        SpeakToAbbot(cityIndex);
        return;
    }
    if (stats.nation == NAT_Indian) {
        SpeakToIndianChief(cityIndex);
        return;
    }
    if (stats.nation > NAT_Dutch) {
        return;
    }

    StartGovernorSceneSounds(false);
    g_gameFlags |= GF_InTownScene;
    int romance = town.romanceProgress;
    g_tavernHighlightMask = 0;
    SetTownSceneText("", 1);
    BeginTownScene(TOWN_SCENE_MANSION, cityIndex);
    int farewell;
    int atWarMask;
    int enemies;
    int enemyCity;
    int enemyDistance;
    // The player's deeds the governor praised; later what the daughter's gift returned. Either keeps the nation's
    // errand from being offered.
    int rewarded;
    int standing;
    int beauty;
    int danceRank;
#ifdef PIRATES_MODERN
    bool promoted = false;  // ResetFavorOnPromotion
#endif

    if (romance == RP_Rescued) {
        PlayTownSceneAnimation(GOVERNOR_ANIM_RESCUED);
        FormatGovernorOpeningRankNameMessage(s_governorRescuedDaughterOpening,
                                             RankWith(stats.nation), 48, 1);
        ShowGovernorBox(g_hudWidth / 8, s_governorDaughterTop, MESSAGE_BOX_NO_TIMEOUT);
        StopTownDialogSounds();
        town.totalDanceScore += s_daughterRescueDanceScore;
        town.romanceProgress++;
        town.playerFavor++;
        AddLogEvent(LE_PlayerRescuedDaughter, cityIndex, 0, 0);
        if (g_player.nLostCitiesFound < s_daughterMaxLostCityMaps) {
            FormatGovernorLostCityStory(static_cast<int>(g_player.nLostCitiesFound));
            g_pendingScreenFlash = s_governorBoxAnchor;
            PlayTownSceneAnimation(DAUGHTER_ANIM_REWARD_INFO);
            ShowGovernorBox(g_hudWidth / 8, s_governorDaughterTop, MESSAGE_BOX_NO_TIMEOUT);
            StopTownDialogSounds();
            GiveMapPiece(MQ_LostCity, stats.xPosLo, stats.yPosLo, 1, 0);
        }
        if (!(g_gameFlags & GF_Married)) {
            FormatGovernorOpeningRankNameMessage(s_governorRingRequest,
                                                 RankWith(stats.nation), 48, 5);
            g_pendingScreenFlash = s_governorBoxAnchor;
            PlayTownSceneAnimation(DAUGHTER_ANIM_RING_REQUEST);
            ShowGovernorBox(g_hudWidth / 8, s_governorDaughterTop, MESSAGE_BOX_NO_TIMEOUT);
            StopTownDialogSounds();
        }
        farewell = GOVERNOR_FAREWELL_DAUGHTER;
        goto sayFarewell;
    }

    PlayTownSceneAnimation(GOVERNOR_ANIM_GREETING);
    FormatGovernorOpeningRankNameMessage(s_governorOrdinaryGreeting,
                                         RankWith(stats.nation), 48, 6);
    g_pendingScreenFlash = s_governorBoxAnchor;
    ShowGovernorBox(g_hudWidth / 8, g_hudHeight / 12, MESSAGE_BOX_NO_TIMEOUT);
    StopTownDialogSounds();
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
    if (s_governorOpeningTestStopAfterGreeting) {
        farewell = GOVERNOR_FAREWELL_ALONE;
        goto sayFarewell;
    }
#endif

    // The nation's wars and treaties.
    {
        ShowGovernorDiplomacySummary(stats, atWarMask, enemies);
        PlayTownSceneAnimation(GOVERNOR_ANIM_WAR);
        g_pendingScreenFlash = s_governorBoxAnchor;
        ShowGovernorBox(g_hudWidth / 12, g_hudHeight / 16, MESSAGE_BOX_NO_TIMEOUT);
        StopTownDialogSounds();
    }

    // The nearest enemy port among the major cities. The shared helper retains the original scan verbatim.
    SelectGovernorNearestEnemy(
        cityIndex, static_cast<eNation>(stats.nation), enemyCity, enemyDistance,
        [](int fromCity, int toCity) { return GetRoughDistanceBetweenCities(fromCity, toCity); },
        [](eNation nation, char other) { return RelationOf(nation, other); });

    // What the player did lately that pleased the nation, and what offended it.
    {
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
        s_governorEventSummaryTestCountingBoxes = true;
#endif
        rewarded = 0;
        const bool listsRunOn = GovernorListsRunOn();
        TavernUtf8Chain pleasedText;
        TavernUtf8Chain* pleasedChain = NULL;
#ifdef PIRATES_MODERN
        if (g_textFormatter.m_language == LANGUAGE_RUSSIAN && !g_bTalkLikeAPirateDay) {
            pleasedChain = &pleasedText;
        }
#endif

        // O19/O20 overwrite the buffer even when no pleased event qualifies.
        const char* pleasedLeadIn = listsRunOn
            ? "I understand that recently "
            : "I understand that recently:\n";
        SetGovernorEventSummaryLeadIn(pleasedChain, pleasedLeadIn, GOV_SUMMARY_C03_FIRST);

        // Select event indexes once. The chain stores text-only formatter operations;
        // it must never replay selection or call DescribeLogEvent during fallback.
        int pleasedEventIndexes[s_governorMaxEventsTold];
        rewarded = SelectGovernorPleasedEventIndexes(
            static_cast<int>(stats.nation), pleasedEventIndexes, s_governorMaxEventsTold);
        for (int selected = 0; selected < rewarded; ++selected) {
            if (listsRunOn && selected != 0) {
                AppendGovernorEventSummaryText(pleasedChain, " and ");
            }
            DescribeGovernorEventSummaryEvent(
                pleasedEventIndexes[selected], pleasedChain, GOV_SUMMARY_C03_MIDDLE, selected);
        }
        if (rewarded != 0 && listsRunOn) {
            AppendGovernorEventSummaryRaw(pleasedChain, ". ");
        }

        unsigned char rank = RankWith(stats.nation);
#ifdef PIRATES_MODERN
        // PromotionDifficulty: the requirement (the Duke's included) multiplied; NoGovernorDiscount: the town's own
        // favour left out. These calculations are deliberately outside formatter fallback callbacks.
        int required = (rank + 1) * (rank + 1) / 2 + g_player.promotions[stats.nation];
        if (g_player.promotions[stats.nation] == R_Duke) {
            required -= R_Duke;
        }
        standing = g_player.favorWithNations[stats.nation] - required * g_promotionDifficulty;
        if (!g_bNoGovernorDiscount) {
            standing += town.playerFavor;
        }
        farewell = GOVERNOR_FAREWELL_ALONE;
#else
        standing = g_player.favorWithNations[stats.nation] - (rank + 1) * (rank + 1) / 2 -
                   g_player.promotions[stats.nation] + town.playerFavor;
        farewell = GOVERNOR_FAREWELL_ALONE;
        if (g_player.promotions[stats.nation] == R_Duke) {
            standing += R_Duke;
        }
#endif
        if (RankWith(stats.nation) == R_None) {
            standing = 0;
        }
        if (rewarded != 0) {
            AppendGovernorEventSummaryText(pleasedChain, "Excellent! The King will be pleased.");
            rank = RankWith(stats.nation);
            if (rank < R_Duke && standing < 0) {
                if (standing < s_promotionSomedayBelow) {
                    AppendGovernorEventSummaryRank(
                        pleasedChain, " Someday you might be promoted to @RANK.", rank + 1);
                } else if (standing < s_promotionWellOnWayBelow) {
                    AppendGovernorEventSummaryRank(
                        pleasedChain, " You're well on your way to the rank of @RANK.", rank + 1);
                } else {
                    AppendGovernorEventSummaryRank(
                        pleasedChain, " Soon you will be promoted to @RANK.", rank + 1);
                }
            }
            AppendGovernorEventSummaryRaw(pleasedChain, "\n");
            PlayTownSceneAnimation(GOVERNOR_ANIM_CONGRATS);
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
            ++s_governorEventSummaryTestWrapCount;
            CaptureGovernorEventSummaryRawBufferForTesting(pleasedChain);
#endif
            if (pleasedChain != NULL) pleasedChain->Wrap(52, 0);
            else WordWrap(52, 0);
            g_pendingScreenFlash = s_governorBoxAnchor;
            ShowGovernorBox(g_hudWidth / 12, g_hudHeight / 16, MESSAGE_BOX_NO_TIMEOUT);
            StopTownDialogSounds();
        } else if (pleasedChain != NULL) {
            // Publish O19/O20 even for an empty list; do not wrap or show a box.
            pleasedChain->PublishAndReset();
        }

        if (standing <= 0) {
            const char* format;
            if (listsRunOn) {
                if (rewarded != 0) {
                    format = "However, it has also come to my attention that ";
                } else {
                    format = "I am troubled to hear that recently ";
                }
            } else if (rewarded != 0) {
                format = "However, it has also come to my attention that:\n";
            } else {
                format = "I am troubled to hear that recently:\n";
            }

            TavernUtf8Chain offendedText;
            TavernUtf8Chain* offendedChain = NULL;
#ifdef PIRATES_MODERN
            if (g_textFormatter.m_language == LANGUAGE_RUSSIAN && !g_bTalkLikeAPirateDay) {
                offendedChain = &offendedText;
            }
#endif
            SetGovernorEventSummaryLeadIn(offendedChain, format, GOV_SUMMARY_C04_FIRST);

            int offendedEventIndexes[s_governorMaxEventsTold];
            const int offences = SelectGovernorOffendedEventIndexes(
                static_cast<int>(stats.nation), offendedEventIndexes, s_governorMaxEventsTold);
            for (int selected = 0; selected < offences; ++selected) {
                if (listsRunOn && selected != 0) {
                    AppendGovernorEventSummaryText(offendedChain, " and ");
                }
                DescribeGovernorEventSummaryEvent(
                    offendedEventIndexes[selected], offendedChain, GOV_SUMMARY_C04_MIDDLE, selected);
            }
            if (offences != 0) {
                if (listsRunOn) {
                    AppendGovernorEventSummaryRaw(offendedChain, ". ");
                }
                AppendGovernorEventSummarySuffix(
                    offendedChain, " Such offenses will not go unpunished!\n");
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
                ++s_governorEventSummaryTestWrapCount;
                CaptureGovernorEventSummaryRawBufferForTesting(offendedChain);
#endif
                if (offendedChain != NULL) offendedChain->Wrap(52, 0);
                else WordWrap(52, 0);
                g_pendingScreenFlash = s_governorBoxAnchor;
                ShowGovernorBox(g_hudWidth / 12, g_hudHeight / 16, MESSAGE_BOX_NO_TIMEOUT);
                StopTownDialogSounds();
            } else if (offendedChain != NULL) {
                // O26 is an observable buffer overwrite even without an offense; no box is shown.
                offendedChain->PublishAndReset();
            }
        }
    }

#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
    if (s_governorEventSummaryTestStopAfterSummaries) {
        memcpy(s_governorEventSummaryTestBuffer, g_strBuffer, sizeof(g_strBuffer));
        s_governorEventSummaryTestCountingBoxes = false;
        farewell = GOVERNOR_FAREWELL_ALONE;
        goto sayFarewell;
    }
#endif

    // A letter of marque, or a promotion and an estate.
    if (g_player.promotions[stats.nation] >= R_Duke) {
        goto grantEstate;
    }
#ifdef PIRATES_MODERN
    if (RankWith(stats.nation) == R_None &&
        g_player.favorWithNations[stats.nation] >= s_governorFavorForLetter * g_promotionDifficulty) {
#else
    if (RankWith(stats.nation) == R_None && g_player.favorWithNations[stats.nation] >= s_governorFavorForLetter) {
#endif
        g_player.promotions[stats.nation]++;
    }
    if (standing < 0 && RankWith(stats.nation) != R_None) {
        goto fencingMaster;
    }
    if (enemies == 0 && RankWith(stats.nation) == R_None) {
        goto fencingMaster;
    }
    if (RankWith(stats.nation) == R_None) {
        int cost = 0;
        for (int other = 0; other <= NAT_Dutch; ++other) {
            if (other != stats.nation && RankWith(other) != R_None) {
                cost += cost == 0 ? s_governorLetterBaseCost : cost;
            }
        }
        if (g_difficulty == DIF_Apprentice) {
            cost = 0;
        }
        short favor = g_player.favorWithNations[stats.nation];
#ifdef PIRATES_MODERN
        TownUtf8Chain text;
        BuildLetterOfMarqueText(text, favor, &cost, static_cast<int>(stats.nation));
        text.Publish();
#else
        g_textFormatter.SetText("I am pleased to offer a Letter of Marque which authorizes you to plunder and sink the ships "
                          "of our enemies!");
        if (favor < 0) {
            cost = favor * -s_governorPardonCostPerDisfavor;
            g_textFormatter.AppendText(" A discreet payment of @NUM gold pieces will allow us to forgive your previous "
                                 "offenses against the @NATIONALITY crown.\n 'That seems reasonable.'\n 'I'll pass.'\n",
                                 cost, (int)stats.nation);
        } else {
            cost -= favor * s_governorLetterCostPerFavor;
            if (cost < 0) {
                cost = 0;
            } else if (cost > s_governorLetterMaxCost) {
                cost = s_governorLetterMaxCost;
            }
            if (cost != 0) {
                g_textFormatter.AppendText(" The cost of this valuable document is a mere @NUM gold pieces.\n 'That seems "
                                     "reasonable.'\n 'I'll pass.'",
                                     cost);
            }
            strcat(g_strBuffer, "\n");
        }
#endif
        if (cost != 0) {
            PlayTownSceneAnimation(GOVERNOR_ANIM_AT_PEACE);
        } else {
            PlayTownSceneAnimation(RankWith(stats.nation) > R_LetterOfMarque ? GOVERNOR_ANIM_PROMOTE : GOVERNOR_ANIM_LETTER);
        }
        WordWrap(48, 0);
        if (g_player.stock[GT_Gold] >= cost) {
            g_pendingScreenFlash = s_governorBoxAnchor;
            int choice = ShowGovernorBox(g_hudWidth / 12, g_hudHeight / 16, MESSAGE_BOX_NO_TIMEOUT);
            StopTownDialogSounds();
            if (choice != LETTER_CHOICE_PASS) {
                g_player.stock[GT_Gold] -= cost;
                g_player.promotions[stats.nation]++;
                if (g_difficulty == DIF_Apprentice) {
                    g_player.favorWithNations[stats.nation]++;
                }
                if (atWarMask != 0) {
                    AddLogEvent(LE_PlayerGotPromoted, stats.nation << 4 | RankWith(stats.nation), atWarMask, 0);
                } else {
                    AddLogEvent(LE_PlayerGotPromoted, stats.nation << 4 | RankWith(stats.nation), 0, 0);
                }
            }
        }
        goto nearestEnemy;
    }
    {
#ifdef PIRATES_MODERN
        promoted = CompleteGovernorPromotion(stats, town, cityIndex);
#else
        CompleteGovernorPromotion(stats, town, cityIndex);
#endif
    }
grantEstate:
    GrantGovernorEstate(stats, town, standing);
#ifdef PIRATES_MODERN
    ResetGovernorFavorAfterPromotion(stats, promoted);
#endif

nearestEnemy:
#ifdef PIRATES_MODERN
    // The pledge remains at the original nearestEnemy boundary; only its complete message changes encoding.
    if (IsFixEnabled(FIX_AllegiancePledge) && CanPledgeAllegiance(stats.nation)) {
        const int rankSnapshot = RankWith(stats.nation);
        const NameRecord playerNameSnapshot = g_playerName;
        const int nationalitySnapshot = (int)stats.nation;
        const bool useUtf8 = g_textFormatter.m_language == LANGUAGE_RUSSIAN && !g_bTalkLikeAPirateDay;
        if (useUtf8) {
            TownUtf8Chain pledgeText;
            TownUtf8Chain::Argument rankArgument = GovernorRankArgument(rankSnapshot);
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
            if (s_governorPledgeTestFailure == 1) {
                rankArgument = TownUtf8Chain::Argument::Number(rankSnapshot);
            }
#endif
            const TownUtf8Chain::Argument playerNameArgument{
                Utf8FormatName::TryCreate(playerNameSnapshot)
            };
            const TownUtf8Chain::Argument nationalityArgument = GovernorNationalityArgument(nationalitySnapshot);
            pledgeText.SetTokens(s_governorAllegiancePledgeText,
                                 {rankArgument, playerNameArgument, nationalityArgument},
                                 [rankSnapshot, playerNameSnapshot, nationalitySnapshot] {
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
                                     ++s_governorPledgeTestLegacyReplayCalls;
#endif
                                     g_textFormatter.SetText(s_governorAllegiancePledgeText,
                                                             rankSnapshot, playerNameSnapshot, nationalitySnapshot);
                                 });
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
            ++s_governorPledgeTestWrapCount;
#endif
            pledgeText.Wrap(48, 0);
            pledgeText.Publish();
        } else {
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
            ++s_governorPledgeTestDirectLegacySetCalls;
            ++s_governorPledgeTestWrapCount;
#endif
            g_textFormatter.SetText(s_governorAllegiancePledgeText,
                                    rankSnapshot, playerNameSnapshot, nationalitySnapshot);
            WordWrap(48, 0);
        }
        PlayTownSceneAnimation(GOVERNOR_ANIM_AT_PEACE);
        g_pendingScreenFlash = s_governorBoxAnchor;
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
        s_governorPledgeTestExpectBox = true;
#endif
        if (ShowGovernorBox(g_hudWidth / 12, g_hudHeight / 16, MESSAGE_BOX_NO_TIMEOUT) == PLEDGE_CHOICE_YES) {
            g_player.allegiance = stats.nation;
            RedressTownScenePlayer(cityIndex, -1);
        }
        StopTownDialogSounds();
    }
#endif
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
    if (s_governorPledgeTestStopAfterPledge) {
        farewell = GOVERNOR_FAREWELL_ALONE;
        goto sayFarewell;
    }
#endif
    // A new privateer is shown the nearest enemy port and, sailing for his first nation, a ship to follow there.
    if (enemyCity != -1 && RankWith(stats.nation) == R_LetterOfMarque && enemyDistance < s_governorMapReach) {
        ShowGovernorNearestEnemyMapNotice(cityIndex, enemyCity, enemyDistance);
        const CityStats& enemy = g_cityStats[enemyCity];
        if (g_player.allegiance == stats.nation &&
            GetRoughDistanceBetweenCities(enemyCity, cityIndex) > s_governorBlockadeMinDistance &&
            (stats.flags & CF_HasPort)) {
            if (!ShowGovernorBlockadeTraderOffer(cityIndex, enemyCity, stats)) {
                goto fencingMaster;
            }
        }
    }

fencingMaster:
    if (IsGovernorFencingMasterOfferRequired()) {
        ShowGovernorFencingMasterOffer(stats);
    }

    // The governor's daughter: she comes in once a visit, to a player of rank enough for her beauty (less for a
    // romancer), or one with a stylish hat, or one she knows.
    beauty = town.daughterBeauty % 4;
    danceRank = ((g_playerSkill != PS_Romance) + 1) * beauty + 2;
    if (stats.flags & (CF_DeclinedMarriage | CF_DaughterCameThisVisit)) {
        goto governorBusiness;
    }
    if (town.romanceProgress == RP_None && !(stats.flags & CF_PromotedThisVisit) &&
        RankWith(stats.nation) < danceRank) {
        goto governorBusiness;
    }
    stats.flags = (eCityFlags)(stats.flags | CF_DaughterCameThisVisit);
    if (RankWith(stats.nation) != R_Captain && RankWith(stats.nation) < danceRank - 1 &&
        g_player.specialItems[IT_StylishHat] < beauty) {
        goto governorBusiness;
    }
    PlayTownSceneAnimation(DAUGHTER_ANIM_ENTERS);
    if (romance == RP_None || romance == RP_DancedWellAgain || (stats.flags & CF_MarriedDaughter)) {
        // The ball.
        int animation;
        int needed;
        if (RankWith(stats.nation) < danceRank) {
            needed = beauty;
            if (needed < s_daughterHatLevelMin) {
                needed = s_daughterHatLevelMin;
            } else if (needed > s_daughterHatLevelMax) {
                needed = s_daughterHatLevelMax;
            }
            if (g_player.specialItems[IT_StylishHat] < needed) {
                g_textFormatter.SetText("The governor's @BEAUTY daughter enters the room, 'My Mr. @PCNAME, you are quite a "
                                  "handsome young ruffian. Perhaps when you have achieved the rank of @RANK, you could "
                                  "escort me to the grand ball!'\n",
                                  beauty, g_playerName, danceRank);
                animation = DAUGHTER_ANIM_ENTERS;
                goto inviteShown;
            }
        }
        if (g_player.specialItems[IT_StylishHat] != 0) {
            g_textFormatter.SetText("The governor's @BEAUTY daughter enters the room, she admires your stylish clothing and "
                              "invites you to this evening's grand ball. Do you...\n Accept her invitation.\n Beat a "
                              "hasty retreat.\n",
                              beauty);
        } else {
            g_textFormatter.SetText("The governor's @BEAUTY daughter enters the room, she seems quite taken with you and "
                              "invites you to this evening's grand ball. Do you...\n Accept her invitation.\n Beat a "
                              "hasty retreat.\n",
                              beauty);
        }
        animation = DAUGHTER_ANIM_INVITES;
    inviteShown:
        PlayTownSceneAnimation(animation);
        if (stats.flags & CF_MarriedDaughter) {
            g_textFormatter.SetText("'Darling! How wonderful to see you again. Surely you will accompany me to this evening's "
                              "grand ball.' Do you...\n Accept her invitation.\n Beat a hasty retreat.\n",
                              beauty);
        }
        WordWrap(48, 0);
        g_pendingScreenFlash = s_governorBoxAnchor;
        int choice = ShowGovernorBox(g_hudWidth / 4 + 16, 12, MESSAGE_BOX_NO_TIMEOUT);
        StopTownDialogSounds();
        if (romance == RP_None && !(stats.flags & CF_MetDaughter)) {
            AddLogEvent(LE_PlayerMetDaughter, cityIndex, 0, 0);
            stats.flags = (eCityFlags)(stats.flags | CF_MetDaughter);
        }
        if (choice == BALL_CHOICE_ACCEPT) {
            if (g_difficulty == DIF_Apprentice) {
                PlayTownSceneAnimation(DAUGHTER_ANIM_INVITE_IDLE);
                g_textFormatter.SetText("Excellent! Just follow my hand gestures and you'll do just fine.\n");
                g_pendingScreenFlash = s_governorBoxAnchor;
                WordWrap(48, 0);
                ShowGovernorBox(g_hudWidth / 4 + 16, 12, MESSAGE_BOX_NO_TIMEOUT);
                StopTownDialogSounds();
            }
            PlayTownSceneAnimation(DAUGHTER_ANIM_TO_BALL);
            g_sceneEndsBoxWait = 1;
            g_strBuffer[0] = '\0';
            ShowGovernorBox(g_hudWidth / 8, g_hudHeight / 16, s_governorWaitTimeout);
            StopTownDialogSounds();
            g_sceneEndsBoxWait = 0;
            EndTownScene();
            if (g_townSceneModelChoice == TOWN_SCENE_TAVERN) {
                g_townSceneModel0->ClearLitNode(g_spActorRoot);
            }
            StopMansionSounds(true);
            int score = Dance(beauty, TRUE, cityIndex);
            StartGovernorSceneSounds(true);
            if (g_townSceneModelChoice == TOWN_SCENE_TAVERN) {
                g_townSceneModel0->SetLitNode(g_spActorRoot);
            }
            BeginTownScene(TOWN_SCENE_MANSION, cityIndex);
            if (score < DANCE_PASS_SCORE) {
                g_textFormatter.SetText("Why, @RANK @PCNAME you are so witty and charming. However, I hope your seamanship "
                                  "is better than your terpsichory!\n",
                                  RankWith(stats.nation), g_playerName);
                PlayTownSceneAnimation(DAUGHTER_ANIM_REWARD_INFO);
            } else {
                if (!(stats.flags & CF_MarriedDaughter)) {
                    town.romanceProgress++;
                }
                town.playerFavor++;
                town.totalDanceScore += score;
                // Her gift's level by the dance's score.
                int level = score > DANCE_GIFT_SCORE_LEVEL1;
                if (score >= DANCE_GIFT_SCORE_LEVEL2) {
                    level = 2;
                }
                if (score >= DANCE_GIFT_SCORE_LEVEL3) {
                    level = 3;
                }
                if (score >= DANCE_GIFT_SCORE_LEVEL4) {
                    level = 4;
                }
                if (score >= DANCE_GIFT_SCORE_LEVEL5) {
                    level = 5;
                }
                if (level < 0) {
                    level = 0;
                } else if (level > s_daughterMaxGift) {
                    level = s_daughterMaxGift;
                }
                rewarded = ReceiveGiftFromDaughter(cityIndex, level);
                farewell = GOVERNOR_FAREWELL_NONE;
                if (g_townSceneAnimation == DAUGHTER_ANIM_FAREWELL) {
                    goto sayFarewell;
                }
            }
            if (g_strBuffer[0] != '\0') {
                WordWrap(56, 0);
                g_pendingScreenFlash = s_governorBoxAnchor;
                ShowGovernorBox(g_hudWidth / 4, s_governorDaughterTop, MESSAGE_BOX_NO_TIMEOUT);
                StopTownDialogSounds();
            }
        } else if (choice == BALL_CHOICE_RETREAT) {
            PlayTownSceneAnimation(DAUGHTER_ANIM_BALL_REFUSED);
            g_strBuffer[0] = '\0';
            g_sceneEndsBoxWait = 1;
            ShowGovernorBox(g_hudWidth / 8, g_hudHeight / 16, s_governorWaitTimeout);
            StopTownDialogSounds();
            g_sceneEndsBoxWait = 0;
            farewell = GOVERNOR_FAREWELL_NONE;
            goto sayFarewell;
        }
    } else if (romance != RP_Kidnapped) {
        g_textFormatter.SetText("The governor's @BEAUTY daughter enters the room, '@RANK @PCNAME, how nice to see you "
                          "again.'\n",
                          beauty, RankWith(stats.nation), g_playerName);
        if (romance > RP_Rescued) {
            g_textFormatter.SetText("The governor's @BEAUTY daughter enters the room, 'Darling! How wonderful to see you "
                              "again.'\n",
                              beauty);
        }
        WordWrap(40, 0);
        g_pendingScreenFlash = s_governorBoxAnchor;
        ShowGovernorBox(g_hudWidth / 6, 16, MESSAGE_BOX_NO_TIMEOUT);
        StopTownDialogSounds();
    }

    if (romance == RP_DancedWell) {
        // C08 (O53-O58) is staged as one message before the original choice/state sequence.
        ShowGovernorJewelryRequest(stats, town);
    } else if (romance == RP_GaveJewelry) {
        ShowGovernorFianceChallenge(stats, town);
    } else if (romance == RP_WonDuel) {
        // C10/O64–O68 and C11/O70–O71 retain the original suitor duel state machine.
        if (RunGovernorSuitorDuel(cityIndex, stats, town, beauty)) {
            farewell = GOVERNOR_FAREWELL_NONE;
            goto sayFarewell;
        }
    } else if (romance == RP_Kidnapped) {
        // Mendoza has taken her: the plea is in g_strBuffer.
        CreateMendozaQuest(cityIndex);
        PlayTownSceneAnimation(GOVERNOR_ANIM_RESCUE_PLEA);
        WordWrap(48, 0);
        g_pendingScreenFlash = s_governorBoxAnchor;
        SetMessagePicture(PIC_MENDOZA, s_governorPictureNoFlag);
        int animation;
        if (ShowGovernorBox(g_hudWidth / 5, s_governorDaughterTop, MESSAGE_BOX_NO_TIMEOUT) == RESCUE_CHOICE_ACCEPT) {
            StopTownDialogSounds();
            animation = GOVERNOR_ANIM_RESCUE_ACCEPT;
        } else {
            StopTownDialogSounds();
            animation = GOVERNOR_ANIM_RESCUE_DECLINE;
        }
        PlayTownSceneAnimation(animation);
        g_strBuffer[0] = '\0';
        g_sceneEndsBoxWait = 1;
        ShowGovernorBox(g_hudWidth / 8, s_governorDaughterTop, s_governorWaitTimeout);
        StopTownDialogSounds();
        g_sceneEndsBoxWait = 0;
        farewell = GOVERNOR_FAREWELL_NONE;
        g_strBuffer[0] = '\0';
        goto sayFarewell;
    }

    // Her gift when the romance went on this visit (the jewelry taken, the fiance beaten).
    {
        int progress = town.romanceProgress;
        if (progress > romance && romance != RP_None && romance != RP_DancedWellAgain && romance < RP_Rescued &&
            romance != RP_GaveJewelry) {
            int level = town.totalDanceScore / s_daughterGiftScorePerLevel / progress;
            g_strBuffer[0] = '\0';
            if (level < s_daughterMinGift) {
                level = s_daughterMinGift;
            } else if (level > s_daughterMaxGift) {
                level = s_daughterMaxGift;
            }
            rewarded = ReceiveGiftFromDaughter(cityIndex, level);
            if (g_strBuffer[0] != '\0') {
                WordWrap(48, 0);
                g_pendingScreenFlash = s_governorBoxAnchor;
                ShowGovernorBox(g_hudWidth / 4, s_governorDaughterTop, MESSAGE_BOX_NO_TIMEOUT);
                StopTownDialogSounds();
            } else {
                farewell = GOVERNOR_FAREWELL_NONE;
                if (g_townSceneAnimation == DAUGHTER_ANIM_FAREWELL) {
                    goto sayFarewell;
                }
            }
        }
    }

    if (romance == RP_GotRescueReward && !(g_gameFlags & GF_Married)) {
        // The proposal.
        PlayTownSceneAnimation(DAUGHTER_ANIM_RING_HOPE);
        const int proposalRankSnapshot = RankWith(stats.nation);
        const NameRecord proposalNameSnapshot = g_playerName;
        ShowGovernorProposalPrompt(proposalRankSnapshot, proposalNameSnapshot);
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
        s_governorProposalTestExpectPrompt = true;
#endif
        if (ShowGovernorBox(g_hudWidth / 8, s_governorDaughterTop,
                            MESSAGE_BOX_NO_TIMEOUT) == PROPOSAL_CHOICE_ASK) {
            StopTownDialogSounds();
            PlayTownSceneAnimation(DAUGHTER_ANIM_PROPOSAL_ACCEPTED);
            const int acceptedReplyRankSnapshot = RankWith(stats.nation);
            const NameRecord acceptedReplyNameSnapshot = g_playerName;
            ShowGovernorProposalAcceptedReply(acceptedReplyRankSnapshot, acceptedReplyNameSnapshot);
            g_sceneEndsBoxWait = 1;
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
            s_governorProposalTestExpectReply = true;
#endif
            ShowGovernorBox(g_hudWidth / 8, s_governorDaughterTop, s_governorWeddingTimeout);
            StopTownDialogSounds();
            SetGovernorWeddingPronouncement();
            g_sceneEndsBoxWait = 0;
            PlayWeddingScene(g_lastCityVisited, 0, 0);
            float fade;
            if (!g_bWeddingMusicPlaying) {
                fade = s_governorFirstWeddingFade;
                g_bWeddingMusicPlaying = 1;
            } else {
                fade = s_governorWeddingFade;
            }
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
            ++s_governorProposalTestWeddingMusicCalls;
#endif
            QueuePlayMusic(S2D_Carib_Town_Main_Music, true, fade, true, -1, -1, -1, NULL, g_townMusicVariant);
            g_gameFlags |= GF_Married;
            town.romanceProgress++;
            stats.flags = (eCityFlags)(stats.flags | CF_MarriedDaughter);
            AddLogEvent(LE_PlayerMarried, cityIndex, 0, 0);
        } else {
            StopTownDialogSounds();
            PlayTownSceneAnimation(DAUGHTER_ANIM_PROPOSAL_DECLINED);
            g_pendingScreenFlash = s_governorBoxAnchor;
            g_sceneEndsBoxWait = 1;
            g_strBuffer[0] = '\0';
            ShowGovernorBox(g_hudWidth / 8, s_governorDaughterTop, s_governorWeddingTimeout);
            StopTownDialogSounds();
            stats.flags = (eCityFlags)(stats.flags | CF_DeclinedMarriage);
            g_sceneEndsBoxWait = 0;
        }
        farewell = GOVERNOR_FAREWELL_NONE;
        goto sayFarewell;
    }

    DescribeNearbyDeliveryMission(cityIndex, s_governorDeliveryReach, -1);
    strcpy(g_townSceneDialogText, "");
    g_townSceneTextPending = 1;
    farewell = GOVERNOR_FAREWELL_DAUGHTER;

governorBusiness:
    // The nation's errand under way, or a new one: an ultimatum or an offer of peace to a nearby colony.
    PlayTownSceneAnimation(GOVERNOR_ANIM_MAP);
    if (town.escortOrAttackMission > 0) {
        int shipIndex = g_missions[town.escortOrAttackMission].ship;
        GetShipName(shipIndex);
        if (g_missions[town.escortOrAttackMission].detailedType == MT_DeliverUltimatum) {
            g_textFormatter.SetText("I trust you will tend to the @SHIPTYPE '@SHIPNAME' which is delivering an ultimatum to "
                              "@CITYNAME.\n",
                              (int)g_ships[shipIndex].type, g_sTmpShipName,
                              g_cityNames[g_ships[shipIndex].destinationCity]);
        }
        if (g_missions[town.escortOrAttackMission].detailedType == MT_DeliverPeaceProposal) {
            g_textFormatter.SetText("I trust you will tend to the @SHIPTYPE '@SHIPNAME' which is delivering a peace treaty to "
                              "@CITYNAME.\n",
                              (int)g_ships[shipIndex].type, g_sTmpShipName,
                              g_cityNames[g_ships[shipIndex].destinationCity]);
        }
        WordWrap(48, 0);
        ShowGovernorBox(g_hudWidth / 8, g_hudHeight / 12, MESSAGE_BOX_NO_TIMEOUT);
        StopTownDialogSounds();
        ShowShipRouteOnMap("", shipIndex, SRK_ShipName);
    }
    if (rewarded == 0 && town.escortOrAttackMission <= 0 &&
        g_player.favorWithNations[stats.nation] + town.playerFavor >= 0 && (stats.flags & CF_HasPort) &&
        (RankWith(stats.nation) > R_LetterOfMarque || enemies == 0) && town.romanceProgress != RP_Kidnapped) {
        int recipient;
        do {
            if (rand() % 3 == 0) {
                recipient = NAT_Spanish;
            } else {
                recipient = rand() % (NAT_Dutch + 1);
            }
        } while (recipient == stats.nation);
        int hunter;
        do {
            hunter = rand() % (NAT_Pirate + 1);
        } while (RelationOf(hunter, stats.nation) != WP_War);
        int target = GetClosestCity(stats.xPosLo, stats.yPosLo, 1 << recipient, ANY_DISTANCE,
                                    CF_Invisible | CF_NoHarbour | CF_Inland);
        if (target != -1 && town.escortOrAttackMission <= 0) {
            int mission = SpawnDeliveryMission(cityIndex, target, rand() % 2 != 0 ? ST_MailRunner : ST_RoyalSloop,
                                               (eNation)hunter, MT_Any);
            town.escortOrAttackMission = mission;
            int shipIndex = g_missions[mission].ship;
            // SpawnDeliveryMission already populated g_sTmpShipName with its one
            // GetShipName call; the formatter helper snapshots it without rerolling.
            const bool peaceProposal = RelationOf(stats.nation, g_cityStats[target].nation) == WP_War;
            BuildGovernorDiplomaticMissionText(g_missions[mission], recipient, target, shipIndex, peaceProposal);
            g_pendingScreenFlash = s_governorBoxAnchor;
            if (ShowGovernorBox(g_hudWidth / 5, s_governorDaughterTop, MESSAGE_BOX_NO_TIMEOUT) == ESCORT_CHOICE_ESCORT) {
                g_ships[shipIndex].flags = (eShipFlags)(g_ships[shipIndex].flags | SF_FollowingPlayer);
            }
            StopTownDialogSounds();
        }
    }

sayFarewell:
    {
        g_pendingScreenFlash = s_governorBoxAnchor;
        const char* format;
        switch (stats.nation) {
            case NAT_Spanish:
                format = "Good Bye, @RANK @PCNAME.\n";
                break;
            case NAT_French:
                format = "Au revoir, @RANK @PCNAME.\n";
                break;
            case NAT_Dutch:
                format = "'Till next time, @RANK @PCNAME.\n";
                break;
            default:
                format = "Good day @RANK @PCNAME.\n";
                break;
        }
        g_textFormatter.SetText(format, RankWith(stats.nation), g_playerName);
        if (farewell == GOVERNOR_FAREWELL_DAUGHTER) {
            g_sceneEndsBoxWait = 1;
            PlayTownSceneAnimation(GOVERNOR_ANIM_EXIT_DAUGHTER);
            ShowGovernorBox(g_hudWidth / 4, g_hudHeight / 12, s_governorWaitTimeout);
            StopTownDialogSounds();
        } else if (farewell == GOVERNOR_FAREWELL_ALONE) {
            g_sceneEndsBoxWait = 1;
            PlayTownSceneAnimation(GOVERNOR_ANIM_EXIT);
            ShowGovernorBox(g_hudWidth / 4, g_hudHeight / 12, s_governorWaitTimeout);
            StopTownDialogSounds();
        }
        g_sceneEndsBoxWait = 0;
        EndTownScene();
        g_gameFlags &= ~GF_InTownScene;
        StopMansionSounds(false);
    }
}

static int SelectGovernorPleasedEventIndexes(int nation, int* selectedIndexes, int maxAccepted)
{
    int accepted = 0;
    int told = -1;
    for (int event = g_logEventCount - 1; event > g_logEventCount - s_governorPleasedEvents; --event) {
        if (event <= 0 || accepted >= maxAccepted) {
            break;
        }
        if ((g_eventLog[event].pleased & (1 << nation)) &&
            (told == -1 || g_eventLog[event].type != g_eventLog[told].type ||
             g_eventLog[event].arg1 != g_eventLog[told].arg1)) {
            selectedIndexes[accepted++] = event;
            told = event;
        }
    }
    return accepted;
}

static int SelectGovernorOffendedEventIndexes(int nation, int* selectedIndexes, int maxAccepted)
{
    int accepted = 0;
    for (int event = g_logEventCount - 1; event > g_logEventCount - s_governorOffendedEvents; --event) {
        if (event <= 0 || accepted >= maxAccepted) {
            break;
        }
        if (g_eventLog[event].offended & (1 << nation)) {
            selectedIndexes[accepted++] = event;
        }
    }
    return accepted;
}

#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
int GovernorTestSelectPleasedEventIndexes(int nation, int maxAccepted, int* selectedIndexes)
{
    return SelectGovernorPleasedEventIndexes(nation, selectedIndexes, maxAccepted);
}

int GovernorTestSelectOffendedEventIndexes(int nation, int maxAccepted, int* selectedIndexes)
{
    return SelectGovernorOffendedEventIndexes(nation, selectedIndexes, maxAccepted);
}
#endif

static void SetGovernorEventSummaryLeadIn(TavernUtf8Chain* text, const char* format, int failurePoint)
{
    if (text != NULL) {
        const char* staged = format;
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
        if (s_governorEventSummaryTestFailure == failurePoint) {
            staged = "\xC0";
        }
#endif
        text->SetLiteral(staged, format);
    } else {
        g_textFormatter.SetText(format);
    }
}

static void AppendGovernorEventSummaryText(TavernUtf8Chain* text, const char* format)
{
    if (text != NULL) text->AppendText(format);
    else g_textFormatter.AppendText(format);
}

static void AppendGovernorEventSummaryRank(TavernUtf8Chain* text, const char* format, int rankIndex)
{
    if (text != NULL) {
        text->AppendText(format, rankIndex);
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
        if (s_governorEventSummaryTestFailure == GOV_SUMMARY_C03_LAST) {
            // Fail after the last real C03 formatter fragment. The no-op legacy
            // callback proves that fallback replays only formatting, not rank work.
            text->AppendLiteral("\xC0", "");
        }
#endif
    } else {
        g_textFormatter.AppendText(format, rankIndex);
    }
}

static void DescribeGovernorEventSummaryEvent(int eventIndex, TavernUtf8Chain* text,
                                               int failurePoint, int selectedIndex)
{
    // The existing EventLog helper is the sole description owner and is called
    // exactly once for each selected index.
    DescribeLogEvent(eventIndex, text);
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
    if (text != NULL && selectedIndex == 1 &&
        s_governorEventSummaryTestFailure == failurePoint) {
        // Force a middle-fragment UTF-8 failure after the second description.
        // Its fallback callback is intentionally a no-op; the event helper is
        // never called again when the chain replays its captured text operations.
        text->AppendLiteral("\xC0", "");
    }
#else
    (void)failurePoint;
    (void)selectedIndex;
#endif
}

static void AppendGovernorEventSummaryRaw(TavernUtf8Chain* text, const char* literal)
{
    if (text != NULL) text->AppendRawLiteral(literal);
    else strcat(g_strBuffer, literal);
}

static void AppendGovernorEventSummarySuffix(TavernUtf8Chain* text, const char* format)
{
    if (text != NULL) {
        const char* staged = format;
#ifdef PIRATES_FORMATTER_PACKAGE_3E_GOVERNOR_TESTING
        if (s_governorEventSummaryTestFailure == GOV_SUMMARY_C04_LAST) {
            staged = "\xC0";
        }
#endif
        text->AppendLiteral(staged, format);
    } else {
        g_textFormatter.AppendText(format);
    }
}

