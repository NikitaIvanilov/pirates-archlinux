#include "townmenu_visit_test_support.h"

#include <algorithm>
#include <cstring>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "core/TextFormat.h"
#include "core/TextWrap.h"
#include "core/StringTable.h"
#include "core/Utf8FormatName.h"
#include "core/Utf8Text.h"
#include "game/CrewAllocation.h"
#include "game/GameGlobals.h"
#include "game/GameState.h"
#include "game/GameTypes.h"
#include "town/TownMenu.h"

namespace {

void Require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

std::string NormalizeWrappedText(std::string_view text) {
    std::string normalized;
    normalized.reserve(text.size());
    bool pendingSpace = false;
    for (unsigned char byte : text) {
        if (byte == ' ' || byte == '\t' || byte == '\n' || byte == '\r' || byte == '\f' || byte == '\v') {
            pendingSpace = !normalized.empty();
            continue;
        }
        if (pendingSpace) normalized.push_back(' ');
        normalized.push_back(static_cast<char>(byte));
        pendingSpace = false;
    }
    return normalized;
}

bool ContainsWrappedText(std::string_view text, std::string_view fragment) {
    return NormalizeWrappedText(text).find(NormalizeWrappedText(fragment)) != std::string::npos;
}

void SetName(NameRecord& record, const char* legacyText, int gender, int plural) {
    record.gender = gender;
    record.plural = plural;
    record.text = legacyText;
}

void AddToken(const char* name, eTextTokenKind kind, const std::vector<std::string>& values = {}) {
    TextVariable* variable = new TextVariable;
    variable->name = name;
    variable->kind = kind;
#if defined(PIRATES_MODERN)
    variable->valuesAreUtf8 = false;
#endif
    for (const std::string& value : values) {
        String item;
        item = value.c_str();
        TextVariable_AddValue(variable, &item);
    }
    g_textFormatter.m_variables.Add(variable);
}

void InitializeFormatter() {
    AddToken("NATIONALITY", TTK_LIST,
             {"Spanish", "English", "French", "Dutch", "Pirate", "Indian", "Jesuit"});
    AddToken("CITYTYPE", TTK_LIST,
             {"Capital", "Town", "Port", "Colony", "Trading Post", "Stronghold", "Village", "Outpost"});
    AddToken("RANK", TTK_LIST,
             {"None", "Letter of Marque", "Captain", "Major", "Colonel", "Admiral",
              "Baron", "Count", "Marquis", "Duke"});
    std::vector<std::string> uniques(64, " unique");
    AddToken("UNIQUES", TTK_LIST, uniques);
    AddToken("CITYNAME", TTK_PERSON);
    AddToken("TOP10", TTK_MALE);
    AddToken("PCNAME", TTK_MALE);
    AddToken("NUM", TTK_NUMBER);

    g_textFormatter.m_language = LANGUAGE_RUSSIAN;
    g_textFormatter.m_tokenPrefix = '@';
    g_textFormatter.m_stringTable = nullptr;
    // The production game binds legacy formatter output to the shared UI buffer.
    // FormatV only publishes there when both fields are configured.
    g_textFormatter.m_output = g_strBuffer;
    g_textFormatter.m_outputSize = sizeof(g_strBuffer);
    StringTable closedTable;
    Utf8Text missing;
    Require(!closedTable.LookupUtf8(0x12345678, &missing),
            "production StringTable must reject lookups when no catalogue is open");
}

void ResetWorld() {
    TownMenuVisitTest::Reset();
    srand(0);
    std::memset(g_strBuffer, 0, sizeof(g_strBuffer));
    std::memset(g_curCityPrices, 0, sizeof(g_curCityPrices));
    std::memset(g_curCityPrevStock, 0, sizeof(g_curCityPrevStock));
    std::memset(g_curCityStock, 0, sizeof(g_curCityStock));

    g_cityStats[0] = CityStats{};
    g_cities[0] = City{};
    g_player = PlayerData{};
    g_ships[0] = Ship{};
    g_ships[1] = Ship{};
    g_topPirates[0] = TopPirate{};
    g_topPirates[1] = TopPirate{};
    g_shipTypes[0] = ShipType{};

    g_cityStats[0].nation = NAT_English;
    g_cityStats[0].type = CT_EnglishCity;
    g_cityStats[0].wealthLevel = 80;
    g_cityStats[0].populationLevel = 11;
    g_cityStats[0].flags = CF_None;

    g_cities[0].playerFavor = 300;
    g_cities[0].baseShopGold = 600;
    g_cities[0].baseRecruitableMen = 0;
    for (int good = 0; good < GOOD_TYPE_COUNT; ++good) {
        g_cities[0].goodPrices[good] = 2;
        g_cities[0].shopGoods[good] = 100;
    }

    g_player.crew = 80;
    g_player.monthsAtSea = 3;
    g_player.allegiance = NAT_English;
    g_player.favorWithNations[NAT_English] = 300;
    g_player.stock[GT_Gold] = 5000;
    g_shipTypes[0].maxCrew = 90;
    g_ships[0].type = 0;
    g_ships[0].crewCount = 0;
    g_topPirates[0].ordinal = 1;

    SetName(g_cityNames[0], "\xCF\xEE\xF0\xF2", NG_FEMALE, 1);          // Порт
    SetName(g_topPirateNames[1], "\xCF\xE8\xF0\xE0\xF2", NG_MALE, 0);   // Пират
    SetName(g_playerName, "\xCA\xE0\xEF\xE8\xF2\xE0\xED", NG_MALE, 0); // Капитан

    g_difficulty = DIF_Journeyman;
    g_elapsedGameTicks = 4 * TICKS_PER_MONTH;
    g_sailingFrameCount = 0;
    g_lastCityVisited = -1;
    g_talkedToInTavern = 0;
    g_curRecruitableMen = 0;
    g_curSpecialItemOffered = 0;
    g_curUpgradeOffered = 0;
    g_tavernRecruitResult = 0;
    g_townMusicVariant = NAT_English;
    g_gameFlags = 0;
    g_pendingScreenFlash = 0.0f;
    g_screenId = 0;
    g_screenDepth = 0;
    std::memset(g_screenStack, 0, sizeof(g_screenStack));
    g_bQuitting = 0;
    g_bWeddingMusicPlaying = 0;

    g_textFormatter.m_language = LANGUAGE_RUSSIAN;
    g_textFormatter.m_stringTable = nullptr;
}

void SetTown(int type, int nation) {
    g_cityStats[0].type = static_cast<eCityType>(type);
    g_cityStats[0].nation = static_cast<char>(nation);
    g_townMusicVariant = nation;
}

const TownMenuVisitTest::CapturedCard& FirstWaitCard() {
    for (const auto& card : TownMenuVisitTest::Cards()) {
        if (card.timeout == TOWN_CARD_WAIT) return card;
    }
    throw std::runtime_error("VisitTown did not show a waiting town card");
}

std::vector<const TownMenuVisitTest::CapturedCard*> WaitCards() {
    std::vector<const TownMenuVisitTest::CapturedCard*> result;
    for (const auto& card : TownMenuVisitTest::Cards()) {
        if (card.timeout == TOWN_CARD_WAIT) result.push_back(&card);
    }
    return result;
}

void RunLeave(const std::vector<int>& choices = {TOWN_OPTION_STATUS + 1}) {
    TownMenuVisitTest::SetChoices(choices);
    Require(VisitTown(0), "VisitTown should complete successfully");
    Require(g_screenDepth == 0, "VisitTown must balance the pushed screen state");
    Require(TownMenuVisitTest::LandscapeAttached(), "landscape must be reattached on exit");
    Require(TownMenuVisitTest::WaterDetail() == 3, "water detail must be restored on exit");
}

void TestTownTypes() {
    struct TownCase {
        int type;
        int nation;
        const char* mustContain;
        const char* mustNotContain;
    };
    const TownCase cases[] = {
        {CT_PirateHaven, NAT_Pirate, "Talk to the Captain", "Talk to the Governor"},
        {CT_IndianVillage, NAT_Indian, "Talk to the Chief", "Visit the Tavern"},
        {CT_JesuitMission, NAT_Jesuit, "Talk to the Abbot", "Visit the Tavern"},
        {CT_Settlement, NAT_English, "Talk to the Mayor", "Talk to the Governor"},
        {CT_EnglishCity, NAT_English, "Talk to the Governor", "Talk to the Mayor"},
    };
    for (const TownCase& test : cases) {
        ResetWorld();
        SetTown(test.type, test.nation);
        RunLeave();
        const std::string text = FirstWaitCard().text;
        Require(text.find(test.mustContain) != std::string::npos, "town-type menu text is missing");
        Require(text.find(test.mustNotContain) == std::string::npos, "town-type menu contains the wrong branch");
        Require(Utf8Text::IsValid(text), "town card must be valid UTF-8");
        Require(text.find("\xD0\x9F\xD0\xBE\xD1\x80\xD1\x82") != std::string::npos,
                "town description must contain the converted UTF-8 city name");
    }
}

void TestWealthVariants() {
    const struct { int wealth; const char* phrase; } cases[] = {
        {0, "quiet and desolate"},
        {40, "baking in the sun"},
        {80, "bustling with activity"},
        {120, "clean and prosperous"},
        {160, "brimming with wealth"},
        {220, "(pop. 2200)."},
    };
    for (const auto& test : cases) {
        ResetWorld();
        g_cityStats[0].wealthLevel = test.wealth;
        RunLeave();
        Require(FirstWaitCard().text.find(test.phrase) != std::string::npos,
                "wealth-level description branch changed");
    }
}

void SetResidentPirate(int shipIndex, unsigned int shipFlags = 0) {
    g_topPirates[1].goldPlundered = 1;
    g_topPirates[1].baseCity = 0;
    g_topPirates[1].shipIndex = static_cast<short>(shipIndex);
    if (shipIndex >= 0) g_ships[shipIndex].flags = static_cast<eShipFlags>(shipFlags);
}

void TestPirateHavenBranches() {
    // No captain here: keep the original captain line.
    ResetWorld();
    SetTown(CT_PirateHaven, NAT_Pirate);
    RunLeave();
    Require(FirstWaitCard().text.find("Talk to the Captain") != std::string::npos,
            "empty haven must address its Captain");

    // A captain with ship == -1 is not an at-sea captain.
    ResetWorld();
    SetTown(CT_PirateHaven, NAT_Pirate);
    SetResidentPirate(-1);
    RunLeave();
    Require(FirstWaitCard().text.find("Talk to ") != std::string::npos,
            "a shipless resident pirate must have the ordinary talk line");
    Require(FirstWaitCard().text.find("(at sea)") == std::string::npos,
            "ship == -1 must not select the at-sea branch");

    // Docked ships use the ordinary talk line and get no return-home side effects.
    ResetWorld();
    SetTown(CT_PirateHaven, NAT_Pirate);
    SetResidentPirate(1, SF_Docked);
    RunLeave();
    Require((g_ships[1].flags & SF_ReturningHome) == 0, "docked pirate ship must not be sent home");
    Require((FirstWaitCard().disabledOptions & (1 << TOWN_OPTION_TALK)) == 0,
            "docked captain must remain talk-enabled");

    // A ship at sea is sent home and the Talk option is disabled.
    ResetWorld();
    SetTown(CT_PirateHaven, NAT_Pirate);
    SetResidentPirate(1, SF_None);
    RunLeave();
    Require((g_ships[1].flags & SF_ReturningHome) != 0, "at-sea ship must receive SF_ReturningHome");
    Require(g_ships[1].startingCity == 18, "at-sea ship must use GetCityNearShip as its starting city");
    Require((FirstWaitCard().disabledOptions & (1 << TOWN_OPTION_TALK)) != 0,
            "at-sea captain's Talk option must be disabled");
    Require(FirstWaitCard().text.find("(at sea)") != std::string::npos,
            "at-sea branch text must be retained");
}

void TestChoiceRemapping() {
    const int towns[] = {CT_IndianVillage, CT_JesuitMission};
    for (int type : towns) {
        for (int original = 0; original <= 3; ++original) {
            ResetWorld();
            const int nation = type == CT_IndianVillage ? NAT_Indian : NAT_Jesuit;
            SetTown(type, nation);
            RunLeave({original, TOWN_OPTION_STATUS + 1});
            switch (original) {
            case 0:
                Require(TownMenuVisitTest::LeaderVisits() == 1, "short-menu choice 0 must map to Talk");
                break;
            case 1:
                Require(TownMenuVisitTest::MerchantVisits() == 1, "short-menu choice 1 must map to Trade");
                break;
            case 2:
                Require(TownMenuVisitTest::StatusVisits() == 1, "short-menu choice 2 must map to Check Status");
                break;
            case 3:
                Require(TownMenuVisitTest::LeaderVisits() == 0 &&
                        TownMenuVisitTest::MerchantVisits() == 0 &&
                        TownMenuVisitTest::StatusVisits() == 0,
                        "short-menu choice 3 must map to Leave");
                break;
            }
        }
    }
}

void TestDivideThresholdsAndDisabledMasks() {
    ResetWorld();
    SetTown(CT_Settlement, NAT_English);
    g_player.monthsAtSea = 1;
    RunLeave();
    Require((FirstWaitCard().disabledOptions & (1 << TOWN_OPTION_DIVIDE_PLUNDER)) != 0,
            "settlement divide option must be disabled before its sea-month threshold");

    ResetWorld();
    SetTown(CT_Settlement, NAT_English);
    g_player.monthsAtSea = 2;
    RunLeave();
    Require((FirstWaitCard().disabledOptions & (1 << TOWN_OPTION_DIVIDE_PLUNDER)) == 0,
            "settlement divide option must be enabled at its threshold");

    ResetWorld();
    SetTown(CT_EnglishCity, NAT_English);
    g_elapsedGameTicks = TICKS_PER_MONTH;
    RunLeave();
    Require((FirstWaitCard().disabledOptions & (1 << TOWN_OPTION_DIVIDE_PLUNDER)) != 0,
            "colony divide option must use elapsed-game months");

    ResetWorld();
    SetTown(CT_EnglishCity, NAT_English);
    g_elapsedGameTicks = 2 * TICKS_PER_MONTH;
    g_cityStats[0].flags = CF_NoHarbour;
    RunLeave();
    Require((FirstWaitCard().disabledOptions & (1 << TOWN_OPTION_DIVIDE_PLUNDER)) == 0,
            "colony divide option must be enabled at its elapsed-month threshold");
    Require((FirstWaitCard().disabledOptions & (1 << TOWN_OPTION_SHIPWRIGHT)) != 0,
            "CF_NoHarbour must still disable Shipwright");
}

void TestLeaveText() {
    const struct { int type; int nation; const char* landing; } cases[] = {
        {CT_PirateHaven, NAT_Pirate, "Leave Pirate Haven"},
        {CT_IndianVillage, NAT_Indian, "Leave Village"},
        {CT_JesuitMission, NAT_Jesuit, "Leave Mission"},
        {CT_Settlement, NAT_English, "Leave Town"},
        {CT_EnglishCity, NAT_English, "Leave Town"},
    };
    for (const auto& test : cases) {
        ResetWorld();
        SetTown(test.type, test.nation);
        g_gameFlags |= GF_InLandingParty;
        RunLeave();
        Require(FirstWaitCard().text.find(test.landing) != std::string::npos,
                "landing-party leave text variant is wrong");
        Require(FirstWaitCard().text.find("Sail away") == std::string::npos,
                "landing-party menu must not offer Sail away");

        ResetWorld();
        SetTown(test.type, test.nation);
        RunLeave();
        Require(FirstWaitCard().text.find("Sail away") != std::string::npos,
                "non-landing-party leave text must be Sail away");
    }
}

void TestRecruitNotification() {
    ResetWorld();
    SetTown(CT_EnglishCity, NAT_English);
    g_difficulty = DIF_Apprentice;
    g_cities[0].baseRecruitableMen = 100;
    g_player.promotions[NAT_English] = R_None;
    g_ships[0].crewCount = 0;
    TownMenuVisitTest::SetCrewHappiness(3);
    RunLeave({TOWN_OPTION_STATUS + 1, 1});
    const auto cards = WaitCards();
    Require(cards.size() >= 2, "recruit notification should show a second waiting card");
    Require(ContainsWrappedText(cards[1]->text, "group of"),
            "recruit notification's first fragment is missing");
    Require(ContainsWrappedText(cards[1]->text, "Let's sign them up."),
            "recruit notification's append fragment is missing");
    Require(Utf8Text::IsValid(cards[1]->text), "recruit notification must be valid UTF-8");
}

void TestGovernorNotification() {
    ResetWorld();
    SetTown(CT_EnglishCity, NAT_English);
    g_difficulty = DIF_Apprentice;
    g_cities[0].baseRecruitableMen = 0;
    g_player.promotions[NAT_English] = R_Captain;
    g_player.favorWithNations[NAT_English] = 300;
    g_cities[0].playerFavor = 300;
    RunLeave({TOWN_OPTION_STATUS + 1, 1});
    const auto cards = WaitCards();
    Require(cards.size() >= 2, "governor notification should show a second waiting card");
    Require(ContainsWrappedText(cards[1]->text, "governor requests"),
            "governor notification's formatted first fragment is missing");
    Require(ContainsWrappedText(cards[1]->text, "tell him I'm coming."),
            "governor notification's append fragment is missing");
    Require(Utf8Text::IsValid(cards[1]->text), "governor notification must be valid UTF-8");
}

void TestMerchantNotification() {
    ResetWorld();
    SetTown(CT_EnglishCity, NAT_English);
    g_difficulty = DIF_Apprentice;
    g_cities[0].baseRecruitableMen = 0;
    g_player.stock[GT_Luxuries] = 100;
    g_player.promotions[NAT_English] = R_None;
    RunLeave({TOWN_OPTION_STATUS + 1, 1});
    const auto cards = WaitCards();
    Require(cards.size() >= 2, "merchant notification should show a second waiting card");
    Require(ContainsWrappedText(cards[1]->text, "merchant will offer a good price"),
            "merchant notification's first fragment is missing");
    Require(ContainsWrappedText(cards[1]->text, "Let's sell them then."),
            "merchant notification's append fragment is missing");
    Require(Utf8Text::IsValid(cards[1]->text), "merchant notification must be valid UTF-8");
}

void TestMutinyNotification(bool singular) {
    ResetWorld();
    SetTown(CT_EnglishCity, NAT_English);
    g_difficulty = DIF_Journeyman;
    g_player.crew = 100;
    g_player.monthsAtSea = 7;
    if (singular) g_player.specialists |= SP_Quartermaster;
    TownMenuVisitTest::SetCrewHappiness(0);

    // In this city branch rand() is consumed three times by restocking before
    // the mutiny roll. Select a deterministic seed that also covers 1 deserter.
    unsigned int seed = 0;
    int expectedDeserters = 0;
    for (; seed < 100000; ++seed) {
        srand(seed);
        (void)rand();
        (void)rand();
        (void)rand();
        expectedDeserters = rand() % 25 + 2;
        if (singular) {
            expectedDeserters /= 2;
            if (expectedDeserters == 1) break;
        } else if (expectedDeserters >= 2) {
            break;
        }
    }
    Require(seed < 100000, "could not find deterministic mutiny seed");
    srand(seed);
    RunLeave();

    const auto cards = WaitCards();
    Require(cards.size() >= 2, "mutiny notification must show a second waiting card");
    Require(ContainsWrappedText(cards[1]->text, "mutinous after 7 months"),
            "mutiny notification must format the months at sea");
    if (singular) {
        Require(ContainsWrappedText(cards[1]->text, "1 crewman has deserted"),
                "singular mutiny wording is wrong");
    } else {
        Require(ContainsWrappedText(cards[1]->text, std::to_string(expectedDeserters) + " crewmen have deserted"),
                "multiple-deserter mutiny wording is wrong");
    }
    Require(g_player.crew == 100 - expectedDeserters,
            "mutiny must subtract the actual random deserter count");
    Require(TownMenuVisitTest::AllocationCalls() == 1,
            "mutiny must call UpdateCrewAndCargoAllocation exactly once");
    Require(TownMenuVisitTest::CrewAtAllocation() == g_player.crew,
            "crew subtraction must occur before UpdateCrewAndCargoAllocation");
    Require(g_strBuffer[0] == '\0', "mutiny path must clear the shared text buffer");
}

void TestNotificationFailureFallsBack() {
    ResetWorld();
    SetTown(CT_EnglishCity, NAT_English);
    g_difficulty = DIF_Apprentice;
    g_cities[0].baseRecruitableMen = 0;
    g_player.promotions[NAT_English] = R_Captain;
    g_player.favorWithNations[NAT_English] = 300;
    g_cities[0].playerFavor = 300;

    // 0x98 is undefined in CP1251. The UTF-8 name bridge must reject it;
    // VisitTown must still display the full notification through the legacy formatter.
    SetName(g_playerName, "\x98", NG_MALE, 0);
    RunLeave({TOWN_OPTION_STATUS + 1, 1});
    const auto cards = WaitCards();
    Require(cards.size() >= 2, "failed UTF-8 name conversion must fall back rather than leave town");
    Require(ContainsWrappedText(cards[1]->text, "governor requests"),
            "legacy fallback must show the complete governor notification");
    Require(ContainsWrappedText(cards[1]->text, "tell him I'm coming."),
            "legacy fallback must include the notification's appended choice fragment");
    Require(!Utf8Text::IsValid(cards[1]->text),
            "legacy fallback must preserve the undefined CP1251 byte instead of publishing UTF-8");
}

void TestRealRussianCatalogueTownDescription() {
    ResetWorld();
    Require(g_textFormatter.LoadTokens("localization/ru/text.ini"),
            "production TextFormatter must load the checked-in Russian text.ini");

    String cataloguePath;
    cataloguePath = "localization/ru/strings.tsv";
    StringTable* catalogue = new StringTable;
    Require(catalogue->Open(&cataloguePath, false, true) == STE_OK,
            "production StringTable must load the checked-in Russian strings.tsv");
    g_textFormatter.m_stringTable = catalogue;
    g_textFormatter.m_language = LANGUAGE_RUSSIAN;

    SetTown(CT_EnglishCity, NAT_English);
    g_cityStats[0].wealthLevel = 80;
    RunLeave();

    const std::string& card = FirstWaitCard().text;
    Require(Utf8Text::IsValid(card), "catalogue-translated town description must be valid UTF-8");
    Require(ContainsWrappedText(
                card, "Порт - колония в землях Англии (население: 2200). Здесь кипит жизнь."),
            "VisitTown must resolve the real CITYNAME, NATIONALITY, CITYTYPE and NUM arguments "
            "through the matching Russian catalogue row");
    Require(!ContainsWrappedText(card, "bustling with activity"),
            "catalogue integration must not silently fall back to the English source description");
}

void TestNonRussianLegacyPath() {
    ResetWorld();
    g_textFormatter.m_language = LANGUAGE_ENGLISH_US;
    RunLeave();
    Require(FirstWaitCard().text.find("Talk to the Governor") != std::string::npos,
            "non-Russian language must use the legacy town formatter");
}

void TestAtSeaSideEffectsAndControlFlow() {
    ResetWorld();
    SetTown(CT_PirateHaven, NAT_Pirate);
    SetResidentPirate(1, SF_None);
    RunLeave();
    Require(g_ships[1].startingCity == 18, "GetCityNearShip result must be stored");
    Require((g_ships[1].flags & SF_ReturningHome) != 0, "return-home flag is missing");
    Require((FirstWaitCard().disabledOptions & (1 << TOWN_OPTION_TALK)) != 0,
            "at-sea Talk option must be disabled");
    Require(TownMenuVisitTest::StreamingInterval() == 10,
            "streaming interval must be restored on the normal exit");
}

} // namespace

int main(int argc, char** argv) {
    try {
        InitializeFormatter();
        const std::string name = argc > 1 ? argv[1] : "town_types";
        if (name == "town_types") TestTownTypes();
        else if (name == "wealth_variants") TestWealthVariants();
        else if (name == "pirate_haven") TestPirateHavenBranches();
        else if (name == "choice_remapping") TestChoiceRemapping();
        else if (name == "divide_masks") TestDivideThresholdsAndDisabledMasks();
        else if (name == "leave_text") TestLeaveText();
        else if (name == "recruit_notification") TestRecruitNotification();
        else if (name == "governor_notification") TestGovernorNotification();
        else if (name == "merchant_notification") TestMerchantNotification();
        else if (name == "mutiny_singular") TestMutinyNotification(true);
        else if (name == "mutiny_multiple") TestMutinyNotification(false);
        else if (name == "notification_failure_fallback") TestNotificationFailureFallsBack();
        else if (name == "real_russian_catalogue") TestRealRussianCatalogueTownDescription();
        else if (name == "non_russian_legacy_path") TestNonRussianLegacyPath();
        else if (name == "at_sea_side_effects") TestAtSeaSideEffectsAndControlFlow();
        else throw std::runtime_error("unknown VisitTown test scenario");

        std::cout << "VisitTown scenario passed: " << name << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "VisitTown test failure: " << error.what() << '\n';
        return 1;
    }
}
