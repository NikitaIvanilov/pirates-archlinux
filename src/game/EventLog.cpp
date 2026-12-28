#include "game/EventLog.h"

#include <new>
#include <string.h>

#include "core/String.h"
#include "core/TextFormat.h"
#include "core/TextWrap.h"
#include "game/CityQueries.h"
#include "game/GameGlobals.h"
#include "game/GameState.h"
#include "game/ShipSpawn.h"
#include "menu/PauseMenu.h"
#include "render/HudDraw.h"
#include "render/InterfaceTexture.h"
#include "ui/FFont.h"
#include "town/TavernUtf8Chain.h"
#ifdef PIRATES_MODERN
#include "core/StringTable.h"
#endif

// Set in LogEntry::type on an entry the logbook does not show (yet).
static const int LOG_ENTRY_HIDDEN = 0x80;

// LE_BountyOfferedForCharacter's arg1 is either this or MT_ApprehendCriminal.
static const int BOUNTY_PRIVATEER_ANNOYS_GOVERNOR = 2;

// One line of a logbook page; an entry that wraps fills several, and its last line carries the entry.
struct LogbookLine
{
    String text;
    int importance;
    int eventIndex;
};

// Lines of text on a logbook page, top to bottom.
static const int LOGBOOK_LINES = 23;
static const int LOGBOOK_WRAP_COLUMNS = 72;
static const int LOGBOOK_WRAP_MAX_LINES = 8;
static const int LOGBOOK_TOP = 65;
static const int LOGBOOK_LINE_HEIGHT = 15;
static const int LOGBOOK_TEXT_SIZE = 75;
static const int LOGBOOK_BACKDROP_PAUSE_MENU = 2;

// What the pause menu's input poll returns for the inputs that close the logbook.
static const int MENU_INPUT_CLICK = 1;
static const int MENU_INPUT_ESCAPE = 27;
static const int MENU_INPUT_SPACE = 32;

// A language from 6 to 11 leaves news lines without the leading dash and the line break.
static bool LogLinesAreDashed()
{
    return g_textFormatter.m_language < 6 || g_textFormatter.m_language > 11;
}

void DrawHudTextRight(const char* text, int x, int y, int colour, FFont* font)
{
    DrawHudText(font, text, x, y, g_hudTextSize, colour, HUD_ALIGN_RIGHT, -1, 0);
}

int AddLogEvent(char eventType, int arg1, int arg2, int arg3)
{
    int index = g_logEventCount;
    memset(&g_eventLog[index], 0, sizeof(LogEntry));
    g_eventLog[index].type = eventType;
    g_eventLog[index].arg1 = arg1;
    g_eventLog[index].arg2 = arg2;
    g_eventLog[index].arg3 = arg3;
    g_eventLog[index].time = g_elapsedGameTicks;
    g_eventLog[index].xPosHi = g_ships[0].xPosHi;
    g_eventLog[index].yPosHi = g_ships[0].yPosHi;
    if (index < EVENT_LOG_CAPACITY - 1) {
        g_logEventCount = index + 1;
    } else {
        memcpy(&g_eventLog[0], &g_eventLog[1], (EVENT_LOG_CAPACITY - 1) * sizeof(LogEntry));
    }
    return index;
}

void DescribeLogEvent(int eventIndex) {
    DescribeLogEvent(eventIndex, NULL);
}

void DescribeLogEvent(int eventIndex, TavernUtf8Chain* textChain)
{

    int arg2 = g_eventLog[eventIndex].arg2;
    int arg3 = g_eventLog[eventIndex].arg3;
    int arg1 = g_eventLog[eventIndex].arg1;
    if (LogLinesAreDashed()) {
        if (textChain != NULL) textChain->AppendRawLiteral("- ");
        else strcat(g_strBuffer, "- ");
    }
    switch (g_eventLog[eventIndex].type) {
    case LE_ImmigrantsFlockingToCity:
        TavernTextSink::AppendText(textChain, "immigrants are flocking to @CITYNAME", g_cityNames[arg1]);
        break;
    case LE_MalariaStruckCity:
        TavernTextSink::AppendText(textChain, "malaria's struck in @CITYNAME", g_cityNames[arg1]);
        break;
    case LE_NewGovernorOutcome:
        if (arg2 == -1) {
            TavernTextSink::AppendText(textChain, "you intercepted the new Governor of @CITYNAME", g_cityNames[arg1]);
        } else {
            TavernTextSink::AppendText(textChain, "there's a new Governor in @CITYNAME", g_cityNames[arg1]);
        }
        break;
    case LE_PiratesAttackedCity:
        TavernTextSink::AppendText(textChain, "pirates attacked @CITYNAME", g_cityNames[arg1]);
        break;
    case LE_NationCapturedCity:
        TavernTextSink::AppendText(textChain, "@NATION has captured the city of @CITYNAME", arg1, g_cityNames[arg2]);
        break;
    case LE_HealthySugarCrop:
        TavernTextSink::AppendText(textChain, "there's a healthy sugar crop in @CITYNAME", g_cityNames[arg1]);
        break;
    case LE_IndiansAttackedCity:
        TavernTextSink::AppendText(textChain, "indians attacked @CITYNAME", g_cityNames[arg1]);
        break;
    case LE_ReinforcementsArrive:
        TavernTextSink::AppendText(textChain, "reinforcements arrive in @CITYNAME", g_cityNames[arg1]);
        break;
    case LE_GoldDiscoveredInCity:
        TavernTextSink::AppendText(textChain, "gold's been discovered in @CITYNAME", g_cityNames[arg1]);
        break;
    case LE_BountyOnPlayerInCity:
        TavernTextSink::AppendText(textChain, "there's a price on your head in @CITYNAME", g_cityNames[arg1]);
        break;
    case LE_PirateHunterFromCity:
        TavernTextSink::AppendText(textChain, "a pirate hunter sails from @CITYNAME", g_cityNames[arg1]);
        break;
    case LE_WarDeclared:
        if (arg2 != 0) {
            TavernTextSink::AppendText(textChain, "you delivered an ultimatum to the @NATIONALITY", arg1 >> 4);
        } else {
            TavernTextSink::AppendText(textChain, "@NATION is at war with @NATION", arg1 & 0xf, arg1 >> 4);
        }
        break;
    case LE_TruceDeclared:
        TavernTextSink::AppendText(textChain, "@NATION is no longer at war with @NATION", arg1 & 0xf, arg1 >> 4);
        break;
    case LE_PeaceTreatySigned:
        if (arg2 != 0) {
            TavernTextSink::AppendText(textChain, "you delivered a peace treaty to the @NATIONALITY", arg1 >> 4);
        } else {
            TavernTextSink::AppendText(textChain, "@NATION and @NATION have signed a Peace Treaty", arg1 & 0xf, arg1 >> 4);
        }
        break;
    case LE_PeaceTreatyCanceled:
        TavernTextSink::AppendText(textChain, "@NATION and @NATION have canceled their Peace Treaty", arg1 & 0xf, arg1 >> 4);
        break;
    case LE_NationOfferingPirateAmnesty:
        TavernTextSink::AppendText(textChain, "@NATION is offering Pirate Amnesty", arg1 & 0xf);
        break;
    case LE_NationCapturedSettlement:
        TavernTextSink::AppendText(textChain, "@NATION has captured the settlement of @CITYNAME", arg1, g_cityNames[arg2]);
        break;
    case LE_PlayerAttackedShip:
        TavernTextSink::AppendText(textChain, "you attacked @ANATIONALITY @SHIPTYPE", arg1 >> 8, arg1 & 0xff);
        break;
    case LE_PlayerCapturedShip:
        switch (arg3) {
        case MT_PiratesAttackTown:
            TavernTextSink::AppendText(textChain, "you captured a band of Pirate raiders");
            break;
        case MT_NationAttacksTown:
            TavernTextSink::AppendText(textChain, "you intercepted @ANATIONALITY invasion force", arg1 >> 8);
            break;
        case MT_IndiansAttackTown:
            TavernTextSink::AppendText(textChain, "you captured an Indian war party");
            break;
        case MT_DeliverTreasure:
            TavernTextSink::AppendText(textChain, "you captured @ANATIONALITY treasure ship", arg1 >> 8);
            break;
        case MT_DeliverMilitaryPayroll:
            TavernTextSink::AppendText(textChain, "you captured @ANATIONALITY payroll courier", arg1 >> 8);
            break;
        case MT_DeliverGrain:
            TavernTextSink::AppendText(textChain, "you captured @ANATIONALITY grain transport", arg1 >> 8);
            break;
        default:
            TavernTextSink::AppendText(textChain, "you captured @ANATIONALITY @SHIPTYPE", arg1 >> 8, arg1 & 0xff);
            break;
        }
        break;
    case LE_PlayerSunkShip:
        switch (arg3) {
        case MT_PiratesAttackTown:
            TavernTextSink::AppendText(textChain, "you intercepted some Pirate raiders");
            break;
        case MT_NationAttacksTown:
            TavernTextSink::AppendText(textChain, "you intercepted @ANATIONALITY invasion force", arg1 >> 8);
            break;
        case MT_IndiansAttackTown:
            TavernTextSink::AppendText(textChain, "you intercepted an Indian war party");
            break;
        case MT_DeliverTreasure:
            TavernTextSink::AppendText(textChain, "you sank @ANATIONALITY treasure ship", arg1 >> 8);
            break;
        case MT_DeliverMilitaryPayroll:
            TavernTextSink::AppendText(textChain, "you sank @ANATIONALITY payroll courier", arg1 >> 8);
            break;
        case MT_DeliverGrain:
            TavernTextSink::AppendText(textChain, "you sank @ANATIONALITY grain transport", arg1 >> 8);
            break;
        default:
            TavernTextSink::AppendText(textChain, "you sank @ANATIONALITY @SHIPTYPE", arg1 >> 8, arg1 & 0xff);
            break;
        }
        break;
    case LE_PlayerVisitedCity:
        switch (g_cityStats[arg1].type) {
        case CT_PirateHaven:
            TavernTextSink::AppendText(textChain, "you visited the haven of @CITYNAME", g_cityNames[arg1]);
            break;
        case CT_IndianVillage:
            TavernTextSink::AppendText(textChain, "you visited the village of @CITYNAME", g_cityNames[arg1]);
            break;
        case CT_JesuitMission:
            TavernTextSink::AppendText(textChain, "you visited the mission of @CITYNAME", g_cityNames[arg1]);
            break;
        case CT_Settlement:
            TavernTextSink::AppendText(textChain, "you visited the settlement of @CITYNAME", g_cityNames[arg1]);
            break;
        default:
            TavernTextSink::AppendText(textChain, "you visited the town of @CITYNAME", g_cityNames[arg1]);
            break;
        }
        break;
    case LE_PlayerGotPromoted: {
        int rank = arg1 & 0xf;
        int nation = arg1 >> 4;
        if (rank > 1) {
            TavernTextSink::AppendText(textChain, "you were promoted to @NATIONALITY @RANK", nation, rank);
        } else {
            TavernTextSink::AppendText(textChain, "you received @ANATIONALITY Letter of Marque", nation);
        }
        break;
    }
    case LE_PlayerGotItem:
        if (arg2 == 0) {
            TavernTextSink::AppendText(textChain, "you acquired @APROP1", arg1);
        } else if (arg2 == 1) {
            TavernTextSink::AppendText(textChain, "you acquired @APROP2", arg1);
        }
        break;
    case LE_PlayerGotSpecialist:
        TavernTextSink::AppendText(textChain, "you recruited a skilled @SPEC", arg1);
        break;
    case LE_PlayerCapturedVillain:
        switch (arg1) {
        case MT_ApprehendCriminal:
            TavernTextSink::AppendText(textChain, "you captured a wanted criminal in @CITYNAME", g_cityNames[arg2]);
            break;
        case MT_DefeatRaymondo:
            TavernTextSink::AppendText(textChain, "you captured the evil Baron Raymondo");
            break;
        case MT_DefeatMendoza:
            TavernTextSink::AppendText(textChain, "you captured the evil Colonel Mendoza");
            break;
        case MT_DefeatMontalban:
            TavernTextSink::AppendText(textChain, "you captured the Marquis de la Montalban");
            break;
        }
        break;
    case LE_PlayerMetDaughter:
        TavernTextSink::AppendText(textChain, "you met the Governor of @CITYNAME's daughter", g_cityNames[arg1]);
        break;
    case LE_PlayerDueledSuitor:
        TavernTextSink::AppendText(textChain, "you dueled a jealous suitor in @CITYNAME", g_cityNames[arg1]);
        break;
    case LE_PlayerRescuedDaughter:
        TavernTextSink::AppendText(textChain, "you rescued the governor of @CITYNAME's daughter", g_cityNames[arg1]);
        break;
    case LE_PlayerMarried:
        TavernTextSink::AppendText(textChain, "you married the governor of @CITYNAME's @BEAUTY daughter", g_cityNames[arg1],
                        g_cities[arg1].daughterBeauty & 3);
        break;
    case LE_PlayerFoundTreasure:
        TavernTextSink::AppendText(textChain, "you found @TOP10's treasure worth @NUM gold!", g_topPirateNames[arg1], arg2);
        break;
    case LE_PlayerRescuedRelative:
        TavernTextSink::AppendText(textChain, "you rescued your @RELATIVE", arg1);
        break;
    case LE_PlayerFoundLostCity:
        TavernTextSink::AppendText(textChain, "you found a great lost treasure!");
        break;
    case LE_PlayerCapturedTown:
        if (arg2 == -1) {
            TavernTextSink::AppendText(textChain, "you sacked the town of @CITYNAME", g_cityNames[arg1]);
        } else {
            TavernTextSink::AppendText(textChain, "you installed @ANATIONALITY governor in @CITYNAME", arg2,
                            g_cityNames[arg1]);
        }
        break;
    case LE_PlayerDefeatedTopPirate:
        TavernTextSink::AppendText(textChain, "you defeated the notorious pirate @TOP10", g_topPirateNames[arg1]);
        break;
    case LE_PlayerMaroonedOrImprisoned:
        if (arg1 == -1) {
            TavernTextSink::AppendText(textChain, "you were marooned on an island");
        } else {
            TavernTextSink::AppendText(textChain, "you were imprisoned in @CITYNAME", g_cityNames[arg1]);
        }
        break;
    case LE_PlayerDefeatedEvilCaptain:
        TavernTextSink::AppendText(textChain, "you defeated an evil captain");
        break;
    case LE_PlayerDefeatedMontalban:
        TavernTextSink::AppendText(textChain, "you vanquished the Marquis Montalban");
        break;
    case LE_SpanishTreasureFleetGoingToCity:
        TavernTextSink::AppendText(textChain, "the Spanish Treasure fleet is headed for @CITYNAME", g_cityNames[arg1]);
        break;
    case LE_SilverTrainInCity:
        TavernTextSink::AppendText(textChain, "the Silver train is in @CITYNAME", g_cityNames[arg1]);
        break;
    case LE_SmugglerGoingToCity:
        TavernTextSink::AppendText(textChain, "@ANATIONALITY smuggler is headed for @CITYNAME", arg1, g_cityNames[arg2]);
        break;
    case LE_TopPirateBasedInCity: {
        const CityStats& base = g_cityStats[g_topPirates[arg1].baseCity];
        int nearCity = GetClosestCity(base.xPosLo, base.yPosLo, NM_All, ANY_DISTANCE,
                                      CF_Unreachable);
        TavernTextSink::AppendText(textChain, "@TOP10 sails out of @CITYNAME near @CITYNAME", g_topPirateNames[arg1],
                        g_cityNames[g_topPirates[arg1].baseCity], g_cityNames[nearCity]);
        break;
    }
    case LE_VillainSeenInCity:
        if (arg2 >= MT_DefeatRaymondo) {
            TavernTextSink::AppendText(textChain, "@EVILNAME was seen in @CITYNAME", g_evilNames[arg2 - MT_DefeatRaymondo],
                            g_cityNames[arg1]);
        } else if (arg2 >= MT_ApprehendCriminal) {
            if (arg3 != 0) {
                TavernTextSink::AppendText(textChain, "Mr. @CHAR. @NPCNAME was seen in @CITYNAME", arg3,
                                g_criminalNames[arg2 - MT_ApprehendCriminal], g_cityNames[arg1]);
            } else {
                TavernTextSink::AppendText(textChain, "Mr. @NPCNAME was seen in @CITYNAME",
                                g_criminalNames[arg2 - MT_ApprehendCriminal], g_cityNames[arg1]);
            }
        } else {
            TavernTextSink::AppendText(textChain, "@TOP10 was seen in @CITYNAME", g_topPirateNames[arg2], g_cityNames[arg1]);
        }
        break;
    case LE_BountyOfferedForCharacter:
        if (arg1 == BOUNTY_PRIVATEER_ANNOYS_GOVERNOR) {
            TavernTextSink::AppendText(textChain, "Gov. of @CITYNAME annoyed by @NATIONALITY privateer", g_cityNames[arg2],
                            (arg3 >> 8) & 0xff);
        } else if (arg1 == MT_ApprehendCriminal) {
            TavernTextSink::AppendText(textChain, "a wanted criminal is hiding in @CITYNAME", g_cityNames[arg2]);
        }
        break;
    }
    if (LogLinesAreDashed()) {
        if (textChain != NULL) textChain->AppendRawLiteral("\n");
        else strcat(g_strBuffer, "\n");
    }
}

void FormatLogbookEntry(int arg1, int eventIndex, int arg2, int arg3, int* pImportance)
{
#ifdef PIRATES_MODERN
    // Stage only when the active Russian catalogue was loaded and validated as UTF-8.
    // Pirate Day must keep the original synchronous legacy formatter route.
    TavernUtf8Chain eventLogTextChain;
    const bool useEventLogUtf8 =
        g_textFormatter.m_language == LANGUAGE_RUSSIAN &&
        !g_bTalkLikeAPirateDay &&
        g_textFormatter.m_stringTable != NULL &&
        g_textFormatter.m_stringTable->IsUtf8Catalogue();
    #define EVENT_LOG_SET_TEXT(...) do { \
        if (useEventLogUtf8) eventLogTextChain.SetText(__VA_ARGS__); \
        else g_textFormatter.SetText(__VA_ARGS__); \
    } while (0)
    #define EVENT_LOG_APPEND_TEXT(...) do { \
        if (useEventLogUtf8) eventLogTextChain.AppendText(__VA_ARGS__); \
        else g_textFormatter.AppendText(__VA_ARGS__); \
    } while (0)
#else
    #define EVENT_LOG_SET_TEXT(...) g_textFormatter.SetText(__VA_ARGS__)
    #define EVENT_LOG_APPEND_TEXT(...) g_textFormatter.AppendText(__VA_ARGS__)
#endif

    *pImportance = LI_News;
    int months = g_eventLog[eventIndex].time / TICKS_PER_MONTH;
    EVENT_LOG_SET_TEXT("@MONTH @NUM: ", months % 12, months / 12 + g_eraStartYear);
    switch (g_eventLog[eventIndex].type) {
    case LE_ImmigrantsFlockingToCity:
        EVENT_LOG_APPEND_TEXT("Immigrants are flocking to @CITYNAME.", g_cityNames[arg1]);
        break;
    case LE_MalariaStruckCity:
        EVENT_LOG_APPEND_TEXT("Malaria strikes @CITYNAME.", g_cityNames[arg1]);
        break;
    case LE_NewGovernorOutcome:
        if (arg2 == -1) {
            EVENT_LOG_APPEND_TEXT("New Governor for @CITYNAME disappears.", g_cityNames[arg1]);
        } else {
            EVENT_LOG_APPEND_TEXT("New Governor in @CITYNAME.", g_cityNames[arg1]);
        }
        break;
    case LE_PiratesAttackedCity:
        EVENT_LOG_APPEND_TEXT("Pirates attack @CITYNAME.", g_cityNames[arg1]);
        break;
    case LE_NationCapturedCity:
        EVENT_LOG_APPEND_TEXT("@NATION captures the city of @CITYNAME.", arg1, g_cityNames[arg2]);
        break;
    case LE_HealthySugarCrop:
        EVENT_LOG_APPEND_TEXT("Healthy sugar crop in @CITYNAME.", g_cityNames[arg1]);
        break;
    case LE_IndiansAttackedCity:
        EVENT_LOG_APPEND_TEXT("Indians attack @CITYNAME.", g_cityNames[arg1]);
        break;
    case LE_ReinforcementsArrive:
        EVENT_LOG_APPEND_TEXT("Reinforcements arrive in @CITYNAME.", g_cityNames[arg1]);
        break;
    case LE_GoldDiscoveredInCity:
        EVENT_LOG_APPEND_TEXT("Gold discovered in @CITYNAME.", g_cityNames[arg1]);
        break;
    case LE_BountyOnPlayerInCity:
        EVENT_LOG_APPEND_TEXT("Price on your head in @CITYNAME.", g_cityNames[arg1]);
        break;
    case LE_PirateHunterFromCity:
        EVENT_LOG_APPEND_TEXT("Pirate hunter sails from @CITYNAME.", g_cityNames[arg1]);
        break;
    case LE_WarDeclared:
        EVENT_LOG_APPEND_TEXT("@NATION at war with @NATION.", arg1 & 0xf, arg1 >> 4);
        break;
    case LE_TruceDeclared:
        EVENT_LOG_APPEND_TEXT("@NATION no longer at war with @NATION.", arg1 & 0xf, arg1 >> 4);
        break;
    case LE_PeaceTreatySigned:
        EVENT_LOG_APPEND_TEXT("@NATION and @NATION sign Peace Treaty.", arg1 & 0xf, arg1 >> 4);
        break;
    case LE_PeaceTreatyCanceled:
        EVENT_LOG_APPEND_TEXT("@NATION and @NATION cancel Peace Treaty.", arg1 & 0xf, arg1 >> 4);
        break;
    case LE_NationOfferingPirateAmnesty:
        EVENT_LOG_APPEND_TEXT("@NATION offers Pirate Amnesty.", arg1 & 0xf);
        break;
    case LE_NationCapturedSettlement:
        EVENT_LOG_APPEND_TEXT("@NATION captures settlement of @CITYNAME.", arg1, g_cityNames[arg2]);
        break;
    case LE_PlayerAttackedShip:
        EVENT_LOG_APPEND_TEXT("Engaged @ANATIONALITY @SHIPTYPE near @CITYNAME.", arg1 >> 8, arg1 & 0xff,
                        g_cityNames[arg2]);
        break;
    case LE_PlayerCapturedShip:
        switch (arg3) {
        case MT_PiratesAttackTown:
            EVENT_LOG_APPEND_TEXT("Captured Pirate raiders near @CITYNAME.", g_cityNames[arg2]);
            break;
        case MT_NationAttacksTown:
            EVENT_LOG_APPEND_TEXT("Intercepted @ANATIONALITY invasion force.", arg1 >> 8);
            break;
        case MT_IndiansAttackTown:
            EVENT_LOG_APPEND_TEXT("Captured an Indian war canoe near @CITYNAME.", g_cityNames[arg2]);
            break;
        case MT_DeliverTreasure:
            EVENT_LOG_APPEND_TEXT("Captured @ANATIONALITY treasure ship near @CITYNAME.", arg1 >> 8,
                            g_cityNames[arg2]);
            break;
        case MT_DeliverMilitaryPayroll:
            EVENT_LOG_APPEND_TEXT("Captured @ANATIONALITY payroll courier near @CITYNAME.", arg1 >> 8,
                            g_cityNames[arg2]);
            break;
        case MT_DeliverGrain:
            EVENT_LOG_APPEND_TEXT("Captured @ANATIONALITY grain transport near @CITYNAME.", arg1 >> 8,
                            g_cityNames[arg2]);
            break;
        default:
            EVENT_LOG_APPEND_TEXT("Captured @ANATIONALITY @SHIPTYPE near @CITYNAME.", arg1 >> 8, arg1 & 0xff,
                            g_cityNames[arg2]);
            break;
        }
        break;
    case LE_PlayerSunkShip:
        switch (arg3) {
        case MT_PiratesAttackTown:
            EVENT_LOG_APPEND_TEXT("Sank Pirate raiders near @CITYNAME.", g_cityNames[arg2]);
            break;
        case MT_NationAttacksTown:
            EVENT_LOG_APPEND_TEXT("Intercepted @ANATIONALITY invasion force.", arg1 >> 8);
            break;
        case MT_IndiansAttackTown:
            EVENT_LOG_APPEND_TEXT("Sank an Indian war canoe near @CITYNAME.", g_cityNames[arg2]);
            break;
        case MT_DeliverTreasure:
            EVENT_LOG_APPEND_TEXT("Sank @ANATIONALITY treasure ship near @CITYNAME.", arg1 >> 8,
                            g_cityNames[arg2]);
            break;
        case MT_DeliverMilitaryPayroll:
            EVENT_LOG_APPEND_TEXT("Sank @ANATIONALITY payroll courier near @CITYNAME.", arg1 >> 8,
                            g_cityNames[arg2]);
            break;
        case MT_DeliverGrain:
            EVENT_LOG_APPEND_TEXT("Sank @ANATIONALITY grain transport near @CITYNAME.", arg1 >> 8,
                            g_cityNames[arg2]);
            break;
        default:
            EVENT_LOG_APPEND_TEXT("Sank @ANATIONALITY @SHIPTYPE near @CITYNAME.", arg1 >> 8, arg1 & 0xff,
                            g_cityNames[arg2]);
            break;
        }
        break;
    case LE_PlayerVisitedCity:
        switch (g_cityStats[arg1].type) {
        case CT_PirateHaven:
            EVENT_LOG_APPEND_TEXT("Visited the haven of @CITYNAME.", g_cityNames[arg1]);
            break;
        case CT_IndianVillage:
            EVENT_LOG_APPEND_TEXT("Visited the village of @CITYNAME.", g_cityNames[arg1]);
            break;
        case CT_JesuitMission:
            EVENT_LOG_APPEND_TEXT("Visited the mission of @CITYNAME.", g_cityNames[arg1]);
            break;
        case CT_Settlement:
            EVENT_LOG_APPEND_TEXT("Visited the settlement of @CITYNAME.", g_cityNames[arg1]);
            break;
        default:
            EVENT_LOG_APPEND_TEXT("Visited the town of @CITYNAME.", g_cityNames[arg1]);
            break;
        }
        break;
    case LE_PlayerGotPromoted: {
        int rank = arg1 & 0xf;
        if (rank > 1) {
            *pImportance = LI_PlayerDeed;
            EVENT_LOG_APPEND_TEXT("Promoted to @NATIONALITY @RANK.", arg1 >> 4, rank);
        } else if (arg2 == 0) {
            EVENT_LOG_APPEND_TEXT("Received @NATIONALITY Letter of Marque.", arg1 >> 4);
        } else {
            // arg2: the nations the governor wants plundered, one bit per nation
            int first = -1;
            int second = -1;
            int third = -1;
            for (int nation = NAT_Spanish; nation <= NAT_Dutch; nation++) {
                if (arg2 & (1 << nation)) {
                    if (first == -1) {
                        first = nation;
                    } else if (second == -1) {
                        second = nation;
                    } else {
                        third = nation;
                    }
                }
            }
            if (first == -1) {
                break;
            }
            if (second == -1) {
                EVENT_LOG_APPEND_TEXT("Governor encourages plundering @NATIONALITY ships.", first);
            } else if (third == -1) {
                EVENT_LOG_APPEND_TEXT("Governor encourages plundering @NATIONALITY and @NATIONALITY ships.",
                                first, second);
            } else {
                EVENT_LOG_APPEND_TEXT("Governor encourages plundering @NATIONALITY, @NATIONALITY and @NATIONALITY ships.",
                                first, second, third);
            }
        }
        break;
    }
    case LE_PlayerGotItem:
        if (arg2 == 0) {
            EVENT_LOG_APPEND_TEXT("Acquired @APROP1.", arg1);
        } else if (arg2 == 1) {
            EVENT_LOG_APPEND_TEXT("Acquired @APROP2.", arg1);
        }
        break;
    case LE_PlayerGotSpecialist:
        EVENT_LOG_APPEND_TEXT("Recruited a skilled @SPEC.", arg1);
        break;
    case LE_PlayerCapturedVillain:
        switch (arg1) {
        case MT_ApprehendCriminal:
            EVENT_LOG_APPEND_TEXT("Captured wanted criminal in @CITYNAME.", g_cityNames[arg2]);
            break;
        case MT_DefeatRaymondo:
            EVENT_LOG_APPEND_TEXT("Captured the evil Baron Raymondo.");
            *pImportance = LI_PlayerDeed;
            break;
        case MT_DefeatMendoza:
            EVENT_LOG_APPEND_TEXT("Captured the evil Colonel Mendoza.");
            *pImportance = LI_PlayerDeed;
            break;
        case MT_DefeatMontalban:
            EVENT_LOG_APPEND_TEXT("Captured the Marquis de la Montalban.");
            break;
        }
        break;
    case LE_PlayerMetDaughter:
        EVENT_LOG_APPEND_TEXT("Met Governor of @CITYNAME's @BEAUTY daughter.", g_cityNames[arg1],
                        g_cities[arg1].daughterBeauty & 3);
        break;
    case LE_PlayerDueledSuitor:
        *pImportance = LI_PlayerDeed;
        EVENT_LOG_APPEND_TEXT("Dueled daughter's jealous suitor in @CITYNAME.", g_cityNames[arg1]);
        break;
    case LE_PlayerRescuedDaughter:
        *pImportance = LI_PlayerDeed;
        EVENT_LOG_APPEND_TEXT("Rescued Governor of @CITYNAME's @BEAUTY daughter.", g_cityNames[arg1],
                        g_cities[arg1].daughterBeauty & 3);
        break;
    case LE_PlayerMarried:
        *pImportance = LI_PlayerDeed;
        EVENT_LOG_APPEND_TEXT("Married Governor of @CITYNAME's @BEAUTY daughter.", g_cityNames[arg1],
                        g_cities[arg1].daughterBeauty & 3);
        break;
    case LE_PlayerFoundTreasure:
        *pImportance = LI_PlayerDeed;
        EVENT_LOG_APPEND_TEXT("Found @TOP10's treasure worth @NUM gold!", g_topPirateNames[arg1], arg2);
        break;
    case LE_PlayerRescuedRelative:
        *pImportance = LI_PlayerDeed;
        EVENT_LOG_APPEND_TEXT("Rescued my @RELATIVE.", arg1);
        break;
    case LE_PlayerFoundLostCity:
        *pImportance = LI_PlayerDeed;
        EVENT_LOG_APPEND_TEXT("Found great lost treasure!");
        break;
    case LE_PlayerCapturedTown:
        if (arg2 == -1) {
            EVENT_LOG_APPEND_TEXT("Sacked the town of @CITYNAME.", g_cityNames[arg1]);
        } else {
            EVENT_LOG_APPEND_TEXT("Installed @ANATIONALITY Governor in @CITYNAME.", arg2, g_cityNames[arg1]);
        }
        break;
    case LE_PlayerDefeatedTopPirate:
        *pImportance = LI_PlayerDeed;
        EVENT_LOG_APPEND_TEXT("Defeated notorious pirate @TOP10.", g_topPirateNames[arg1]);
        break;
    case LE_PlayerMaroonedOrImprisoned:
        if (arg1 == -1) {
            EVENT_LOG_APPEND_TEXT("Marooned on a deserted island.");
        } else {
            EVENT_LOG_APPEND_TEXT("Imprisoned in the city of @CITYNAME.", g_cityNames[arg1]);
        }
        break;
    case LE_PlayerDefeatedEvilCaptain:
        EVENT_LOG_APPEND_TEXT("Took command of a Pirate ship.");
        break;
    case LE_PlayerDefeatedMontalban:
        *pImportance = LI_Montalban;
        EVENT_LOG_APPEND_TEXT("Vanquished the Marquis Montalban!");
        break;
    case LE_SpanishTreasureFleetGoingToCity:
        EVENT_LOG_APPEND_TEXT("Treasure fleet headed for @CITYNAME.", g_cityNames[arg1]);
        break;
    case LE_SilverTrainInCity:
        EVENT_LOG_APPEND_TEXT("Silver train in @CITYNAME.", g_cityNames[arg1]);
        break;
    case LE_SmugglerGoingToCity:
        EVENT_LOG_APPEND_TEXT("@NATIONALITY smuggler headed for @CITYNAME.", arg1, g_cityNames[arg2]);
        break;
    case LE_TopPirateBasedInCity: {
        const CityStats& base = g_cityStats[g_topPirates[arg1].baseCity];
        int nearCity = GetClosestCity(base.xPosLo, base.yPosLo, NM_All, ANY_DISTANCE,
                                      CF_Unreachable);
        EVENT_LOG_APPEND_TEXT("@TOP10 sails out of @CITYNAME near @CITYNAME.", g_topPirateNames[arg1],
                        g_cityNames[g_topPirates[arg1].baseCity], g_cityNames[nearCity]);
        break;
    }
    case LE_VillainSeenInCity:
        if (arg2 >= MT_DefeatRaymondo) {
            EVENT_LOG_APPEND_TEXT("@EVILNAME seen in @CITYNAME.", g_evilNames[arg2 - MT_DefeatRaymondo],
                            g_cityNames[arg1]);
        } else if (arg2 >= MT_ApprehendCriminal) {
            if (arg3 != 0) {
                EVENT_LOG_APPEND_TEXT("Mr. @CHAR. @NPCNAME seen in @CITYNAME.", arg3,
                                g_criminalNames[arg2 - MT_ApprehendCriminal], g_cityNames[arg1]);
            } else {
                EVENT_LOG_APPEND_TEXT("Mr. @NPCNAME seen in @CITYNAME.",
                                g_criminalNames[arg2 - MT_ApprehendCriminal], g_cityNames[arg1]);
            }
        } else {
            EVENT_LOG_APPEND_TEXT("@TOP10 seen in @CITYNAME.", g_topPirateNames[arg2], g_cityNames[arg1]);
        }
        break;
    case LE_BountyOfferedForCharacter:
        if (arg1 == BOUNTY_PRIVATEER_ANNOYS_GOVERNOR) {
            EVENT_LOG_APPEND_TEXT("Gov. of @CITYNAME annoyed by @NATIONALITY privateer.", g_cityNames[arg2],
                            (arg3 >> 8) & 0xff);
        } else if (arg1 == MT_ApprehendCriminal) {
            EVENT_LOG_APPEND_TEXT("Wanted criminal hiding in @CITYNAME.", g_cityNames[arg2]);
        }
        break;
    }

#ifdef PIRATES_MODERN
    // Publish once, after every fragment has succeeded. On failure the chain
    // replays the complete legacy formatter sequence without re-running gameplay.
    if (useEventLogUtf8) {
        eventLogTextChain.PublishAndReset();
    }
#endif
#undef EVENT_LOG_SET_TEXT
#undef EVENT_LOG_APPEND_TEXT
}
void ShowLogbookPage(int backdrop, const char* backgroundImage, int showTypes, int unhideTypes, int x)
{
    int importance = LI_News;
    bool quit = false;
    LogbookLine lines[LOGBOOK_LINES];
    for (int i = 0; i < LOGBOOK_LINES; i++) {
        lines[i].importance = LI_News;
        lines[i].eventIndex = -1;
    }

    // Fill the page bottom up, newest entry last; a negative x only formats the entry that many back from the
    // newest into g_strBuffer.
    int row = LOGBOOK_LINES - 1;
    for (int age = LOGBOOK_LINES - 1; age >= 0 && row >= 0; age--, row--) {
        if (x < 0) {
            age = x + LOGBOOK_LINES;
        }
        int index = (g_logEventCount + age + EVENT_LOG_CAPACITY - LOGBOOK_LINES) % EVENT_LOG_CAPACITY;
        if (x < 0) {
            age = 0;
        }
        if (unhideTypes & g_eventLog[index].type) {
            g_eventLog[index].type &= ~LOG_ENTRY_HIDDEN;
        }
        if (g_eventLog[index].type < 0 || !(showTypes & g_eventLog[index].type)) {
            continue;
        }
        FormatLogbookEntry(g_eventLog[index].arg1, index, g_eventLog[index].arg2, g_eventLog[index].arg3,
                           &importance);
        if (x < 0) {
            return;
        }
        int lineCount = WordWrap(LOGBOOK_WRAP_COLUMNS, LOGBOOK_WRAP_MAX_LINES);
        row += 1 - lineCount;
        if (row < 0) {
            break;
        }
        if (lineCount == 1) {
            lines[row].text = g_strBuffer;
            lines[row].importance = importance;
            lines[row].eventIndex = index;
        } else {
            String text;
            text = g_strBuffer;
            int pos = 0;
            LogbookLine* line = &lines[row];
            do {
                row++;
                line->text = text.Tokenize(&pos, '\n');
                line++;
            } while (pos >= 0);
            row--;
            lines[row].importance = importance;
            lines[row].eventIndex = index;
            row += 1 - lineCount;
        }
    }
    if (x < 0) {
        return;
    }

    int input;
    do {
        if (g_bQuitting) {
            quit = true;
        }
        if (backdrop == LOGBOOK_BACKDROP_PAUSE_MENU) {
            DrawPauseMenuBackdrop(g_pPauseMenu, false);
        } else {
            int screenWidth = g_hudWidth;
            int screenHeight = g_hudHeight;
            int width = screenWidth;
            int height = screenHeight;
            NiTexture* texture = LoadInterfaceTexture(backgroundImage, 0, 0, &width, &height);
            DrawHudQuad(texture, 0, 0, width, height, 0, 0, screenWidth, screenHeight, 0xffffffff, 0);
        }
        int y = LOGBOOK_TOP;
        for (int i = 0; i < LOGBOOK_LINES; i++) {
            if (lines[i].text.Length() != 0) {
                g_hudTextSize = LOGBOOK_TEXT_SIZE;
                g_pCurrentFont = g_pDefaultFont;
                MeasureText(g_pDefaultFont, lines[i].text.m_chars, false);
                DrawHudText(NULL, lines[i].text.m_chars, x, y, g_hudTextSize, -1, HUD_ALIGN_LEFT, -1, 0);
                y += LOGBOOK_LINE_HEIGHT;
            }
        }
        input = GetPauseMenuInput(g_pPauseMenu, false);
    } while (input != MENU_INPUT_CLICK && input != MENU_INPUT_ESCAPE && input != MENU_INPUT_SPACE && !quit);
}

bool AddOrUpdateOldEventLog(int kind, int location, int flags) {
    for (int i = 0; i < OLD_EVENT_LOG_SIZE; i++) {
        if (g_oldEventLog[i].kind == kind && g_oldEventLog[i].locationLo == location) {
            g_oldEventLog[i].flags = flags;
            return true;
        }
    }
    for (int i = 0; i < OLD_EVENT_LOG_SIZE; i++) {
        if (g_oldEventLog[i].kind == -1) {
            g_oldEventLog[i].kind = kind;
            g_oldEventLog[i].locationLo = location;
            g_oldEventLog[i].flags = flags;
            return true;
        }
    }
    return false;
}
