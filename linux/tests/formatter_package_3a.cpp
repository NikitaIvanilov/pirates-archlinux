#include "formatter_package_3a_test_support.h"
#include "utf8_name_lifecycle_support.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "core/StringTable.h"
#include "core/TextWrap.h"
#include "core/Utf8FormatName.h"
#include "core/Utf8Text.h"
#include "game/GameGlobals.h"
#include "input/Input.h"
#include "town/TradeScreen.h"
#include "town/Shipwright.h"

namespace {
void Require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

void DisableFormatterToken(const char* token) {
    for (unsigned int i = 0; i < g_textFormatter.m_variables.GetSize(); ++i) {
        TextVariable* variable = g_textFormatter.m_variables.GetAt(i);
        if (_stricmp(variable->name.m_chars, token) == 0) {
            const std::string brokenName = std::string("BROKEN_") + token;
            variable->name = brokenName.c_str();
            return;
        }
    }
    throw std::runtime_error(std::string("formatter token not found: ") + token);
}

const Package3AEvent* FindFirstSource(const char* source) {
    for (const Package3AEvent& event : Package3AEvents()) {
        if (event.formatted && event.source == source) return &event;
    }
    return NULL;
}

const Package3AEvent* FindContaining(const char* fragment) {
    for (const Package3AEvent& event : Package3AEvents()) {
        if (event.formatted && event.source.find(fragment) != std::string::npos) return &event;
    }
    return NULL;
}

int CountSource(const char* source) {
    int count = 0;
    for (const Package3AEvent& event : Package3AEvents()) {
        if (event.formatted && event.source == source) ++count;
    }
    return count;
}

void RequireUtf8Events() {
    for (const Package3AEvent& event : Package3AEvents()) {
        Require(event.formatted, ("consumer produced no fallback text: " + event.source).c_str());
        if (event.utf8Formatted) {
            Utf8Text text;
            Require(Utf8Text::TryCreate(event.text, text), "UTF-8 formatter emitted invalid UTF-8");
        }
    }
}

void Setup() {
    Package3AReset();
    Package3AResetGameState();
    Package3AInitializeFormatter();
    Package3ASetPlayerNames();
}

void FillMerchant(int* stock, int* prices) {
    memset(stock, 0, sizeof(int) * GOOD_TYPE_COUNT);
    memset(prices, 0, sizeof(int) * GOOD_TYPE_COUNT);
    stock[GT_Gold] = 30000;
    prices[GT_Gold] = 1; // Non-zero identifies the merchant path.
    for (int good = GT_Food; good <= GT_Cannons; ++good) {
        stock[good] = 10 + good;
        prices[good] = 5 + good * 3;
        g_player.stock[good] = 6 + good;
    }
    g_player.stock[GT_Gold] = 100000;
}

void TradeDrawMerchant() {
    Setup();
    int stock[GOOD_TYPE_COUNT], prices[GOOD_TYPE_COUNT];
    FillMerchant(stock, prices);
    TradeScreen screen(false, 0, TM_Merchant, stock, prices, TRADE_NO_PRIZE);
    screen.Draw();

    Require(Package3AHas("Sell All!"), "T7 Sell All literal was not executed");
    Require(Package3AHas("@PCNAME"), "T8 player-name bridge was not executed");
    Require(Package3AHas("@TRADER"), "T9 trader token was not executed");
    Require(CountSource("@ITEM") == GOOD_TYPE_COUNT, "T14 must format every goods row, including gold");
    Require(Package3AHas("(@NUM months)"), "T12 month count was not formatted");
    Require(Package3AHas("Space in hold: @NUM tons"), "T15 hold-space text was not formatted");
    Require(Package3AHas("Total stock: @NUM tons"), "T16 merchant stock total was not formatted");

    const Package3AEvent* trader = FindContaining("@TRADER");
    Require(trader != NULL && trader->text.find("Торговец") != std::string::npos,
            "T9 TM_Merchant must map to the first trader entry");
    const Package3AEvent* name = Package3AFindLast("@PCNAME");
    Require(name != NULL && name->text.find("Иван") != std::string::npos,
            "T8 must decode the CP1251 player name through the UTF-8 name bridge");
    const Package3AEvent* firstItem = NULL;
    for (const Package3AEvent& event : Package3AEvents()) {
        if (event.formatted && event.source == "@ITEM") {
            firstItem = &event;
            break;
        }
    }
    Require(firstItem != NULL && firstItem->text == "Золото",
            "T14 must format the gold item even though the row does not draw its item label");
    Require(CountSource("@NUM gold") == 8,
            "T10/T11 gold variants and all six T13 price values must use Number arguments");
    Require(CountSource("@NUM guns") == 2,
            "T10/T11 cannon variants must each use the Number argument");
    Require(CountSource("@NUM tons") == 10,
            "T10/T11 tonnage variants must each use the Number argument");
    RequireUtf8Events();
}

void TradeDrawLoot() {
    Setup();
    int stock[GOOD_TYPE_COUNT] = {};
    int prices[GOOD_TYPE_COUNT] = {};
    stock[GT_Gold] = 1450;
    for (int good = GT_Food; good <= GT_Cannons; ++good) stock[good] = 2 + good;
    prices[GT_Gold] = 0; // Loot mode is determined by the zero gold price.
    TradeScreen screen(false, 0, TM_Loot, stock, prices, TRADE_NO_PRIZE);
    screen.Draw();

    Require(Package3AHas("Take All!"), "T6 Take All literal was not executed");
    Require(Package3AHas("@TRADER"), "T9 loot trader token was not executed");
    Require(Package3AHas("@NUM gold pieces plundered!"), "T17 plundered-gold text was not formatted");
    Require(Package3AHas("Total cargo: @NUM tons"), "T16 loot cargo total was not formatted");
    const Package3AEvent* trader = FindContaining("@TRADER");
    Require(trader != NULL && trader->text.find("Добыча!") != std::string::npos,
            "T9 TM_Loot must map to the second trader entry");
    RequireUtf8Events();
}

void TradeTooltips() {
    Setup();
    int stock[GOOD_TYPE_COUNT], prices[GOOD_TYPE_COUNT];
    FillMerchant(stock, prices);
    Package3ASetInput({VK_ESCAPE});
    {
        TradeScreen screen(false, 0, TM_Merchant, stock, prices, TRADE_NO_PRIZE);
        screen.m_listener->m_activeButton = TRADE_BUTTON_BUY + (GT_Food - GT_Food);
        screen.Run();
        Require(Package3AHas("Buy @ITEM for @NUM gold"), "T1 buy tooltip was not executed");
        const Package3AEvent* tip = Package3AFindLast("Buy @ITEM for @NUM gold");
        Require(tip != NULL && tip->text == "Купить «Провизия» за 8 золотых",
                "T1 must keep the Food ListIndex and the Number price in order");
    }

    Setup();
    FillMerchant(stock, prices);
    prices[GT_Food] = 0;
    Package3ASetInput({VK_ESCAPE});
    {
        TradeScreen screen(false, 0, TM_Loot, stock, prices, TRADE_NO_PRIZE);
        screen.m_listener->m_activeButton = TRADE_BUTTON_BUY + (GT_Food - GT_Food);
        screen.Run();
        Require(Package3AHas("Take @ITEM"), "T3 take tooltip was not executed");
        const Package3AEvent* tip = Package3AFindLast("Take @ITEM");
        Require(tip != NULL && tip->text == "Взять «Провизия»",
                "T3 must pass the Food ListIndex without a price argument");
    }

    Setup();
    FillMerchant(stock, prices);
    Package3ASetInput({VK_ESCAPE});
    {
        TradeScreen screen(false, 0, TM_Merchant, stock, prices, TRADE_NO_PRIZE);
        screen.m_listener->m_activeButton = TRADE_BUTTON_SELL + (GT_Food - GT_Food);
        screen.Run();
        Require(Package3AHas("Sell @ITEM for @NUM gold"), "T2 sell tooltip was not executed");
        const Package3AEvent* tip = Package3AFindLast("Sell @ITEM for @NUM gold");
        Require(tip != NULL && tip->text == "Продать «Провизия» за 8 золотых",
                "T2 must keep the Food ListIndex before the Number price");
    }

    Setup();
    FillMerchant(stock, prices);
    prices[GT_Food] = 0;
    Package3ASetInput({VK_ESCAPE});
    {
        TradeScreen screen(false, 0, TM_Loot, stock, prices, TRADE_NO_PRIZE);
        screen.m_listener->m_activeButton = TRADE_BUTTON_SELL + (GT_Food - GT_Food);
        screen.Run();
        Require(Package3AHas("Drop @ITEM"), "T4 drop tooltip was not executed");
        const Package3AEvent* tip = Package3AFindLast("Drop @ITEM");
        Require(tip != NULL && tip->text == "Сбросить «Провизия»",
                "T4 must pass the Food ListIndex without a price argument");
    }

    Setup();
    FillMerchant(stock, prices);
    g_package3ATestHitRegion = TR_SellAll;
    Package3ASetInput({VK_ESCAPE});
    {
        TradeScreen screen(false, 0, TM_Merchant, stock, prices, TRADE_NO_PRIZE);
        const int expectedValue = screen.GetSellAllValue();
        screen.Run();
        Require(Package3AHas("Sell all cargo for @NUM gold"), "T5 sell-all tooltip was not executed");
        const Package3AEvent* tip = Package3AFindLast("Sell all cargo for @NUM gold");
        const std::string expectedText =
            "Продать весь груз за " + std::to_string(expectedValue) + " золотых";
        Require(tip != NULL && tip->text == expectedText,
                "T5 must pass the computed sell-all value as a Number");
    }
    RequireUtf8Events();
}

void PrepareShipwright(int gold, short upgrades, int food = 0) {
    Package3AResetGameState();
    Package3ASetPlayerNames();
    g_player.nShips = 2;
    g_ships[0].type = ST_Sloop;
    g_ships[1].type = ST_Sloop;
    g_shipTypes[ST_Sloop].size = 50;
    g_shipTypes[ST_Sloop].maxCargo = 200;
    g_shipTypes[ST_Sloop].maxCrew = 80;
    g_shipTypes[ST_Sloop].maxCannons = 20;
    g_ships[0].sailDamage = 25;
    g_ships[0].hullDamage = 35;
    g_ships[0].upgrades = upgrades;
    g_ships[0].nameIndex = 0;
    g_player.stock[GT_Gold] = gold;
    g_player.crew = 20;
    g_player.stock[GT_Food] = food;
    g_cityStats[0].nation = NAT_English;
    g_cityStats[0].type = CT_EnglishCity;
    g_package3ATestShipIndex = 0;
}

void ShipwrightRun(int upgrade, int gold, short ownedUpgrades, int food = 0) {
    PrepareShipwright(gold, ownedUpgrades, food);
    Package3ASetInput({VK_ESCAPE});
    Shipwright screen(upgrade, 0);
    screen.m_listener->m_activeButton = SHIPWRIGHT_BUTTON_SHIP;
    screen.Run();
}

void ShipwrightStandard() {
    Setup();
    ShipwrightRun(0, 100000, (short)(1 << 2), 250);
    Require(Package3AHas("@SHIPTYPE (@NUM tons)"), "S1 ship type/tonnage was not formatted");
    Require(Package3AHas("'@SHIPNAME'"), "S2 ship name was not formatted");
    Require(Package3AHas("You will need to dispose of @NUM tons of cargo if you sell this ship.\n"),
            "S3 cargo-disposal text was not formatted");
    Require(Package3AHas("Sail Damage: @NUM%"), "S4 sail damage was not formatted");
    Require(Package3AHas("Hull Damage: @NUM%"), "S5 hull damage was not formatted");
    Require(Package3AHas("S7"), "S7 offered upgrade was not formatted");
    Require(Package3AHas("Gold: @NUM"), "S9 gold amount was not formatted");
    Require(Package3AHas("Space in hold: @NUM tons"), "S10 hold-space text was not formatted");
    Require(Package3AHas("@UPGRADE"), "S11 owned upgrade list was not formatted");
    Require(Package3AHas("Repair\n@NUM gold"), "S12 repair button was not formatted");
    Require(Package3AHas("Sell\n@NUM gold"), "S13 sale button was not formatted");
    Require(Package3AHas("Upgrade: @UPGRADE\n@NUM gold"), "S14 upgrade button was not formatted");
    Require(Package3AHas("Ship #@NUM"), "S15 ship-number text was not formatted");
    const Package3AEvent* name = Package3AFindLast("'@SHIPNAME'");
    Require(name != NULL && name->text.find("Альбатрос") != std::string::npos,
            "S2 must decode the CP1251 ship name");
    const Package3AEvent* shipType = Package3AFindLast("@SHIPTYPE (@NUM tons)");
    const bool isSloop = shipType != NULL &&
                         (shipType->text.find("Шлюп") != std::string::npos ||
                          shipType->text.find("шлюп") != std::string::npos);
    Require(isSloop && shipType->text.find("200") != std::string::npos,
            "S1 must use the real SHIPTYPE ListIndex and the numeric tonnage argument");
    const Package3AEvent* upgradeName = FindFirstSource("@UPGRADE");
    Require(upgradeName != NULL && upgradeName->text == "Тройные гамаки",
            "S11 must map the owned-upgrade ListIndex to its real Russian catalogue value");
    const Package3AEvent* upgradeButton = Package3AFindLast("Upgrade: @UPGRADE\n@NUM gold");
    Require(upgradeButton != NULL &&
                upgradeButton->text.find("Upgrade: Медная обшивка\n") == 0,
            "S14 must select the offered upgrade at the supplied ListIndex");
    RequireUtf8Events();
}

void ShipwrightOwnedUpgrade() {
    Setup();
    ShipwrightRun(0, 100000, (short)(1 << 0));
    const char* source = "The shipwright can upgrade your ships with @UPGRADE (@UPGRADED).";
    Require(Package3AHas(source), "S6 owned-upgrade text was not formatted");
    const Package3AEvent* owned = Package3AFindLast(source);
    Require(owned != NULL &&
                owned->text.find("Медная обшивка (быстрее поворачивать)") != std::string::npos,
            "S6 must preserve the separate UPGRADE and linked UPGRADED ListIndex values");
    Require(Package3AFindLast("S7") == NULL, "owned upgrade must not take the offered-upgrade path");
    RequireUtf8Events();
}

void ShipwrightUnaffordableCost() {
    Setup();
    PrepareShipwright(0, 0);
    const int expectedCost = GetShipUpgradeCost(0, 0);
    Package3ASetInput({VK_ESCAPE});
    Shipwright screen(0, 0);
    screen.m_listener->m_activeButton = SHIPWRIGHT_BUTTON_SHIP;
    screen.Run();

    const Package3AEvent* first = Package3AFindLast("S7");
    const Package3AEvent* cost = Package3AFindLast("S8");
    const Package3AEvent* combined = Package3AFindLast("S7+S8");
    Require(first != NULL && first->formatted, "S7 offer prefix must format");
    Require(cost != NULL && cost->formatted, "S8 cost fragment must append for an unaffordable upgrade");
    Require(combined != NULL && combined->formatted, "S7+S8 message must publish after both fragments succeed");
    const std::size_t upgradeName = combined->text.find("Медная обшивка");
    const std::size_t upgradedEffect = combined->text.find("быстрее поворачивать");
    const std::size_t costValue = combined->text.rfind(std::to_string(expectedCost));
    Require(upgradeName != std::string::npos && upgradedEffect != std::string::npos &&
                costValue != std::string::npos,
            "S7 and S8 must both preserve their selected values");
    Require(upgradeName < upgradedEffect && upgradedEffect < costValue,
            "S7 offer fragment must precede the S8 cost fragment");
    RequireUtf8Events();
}

void ShipwrightUnaffordableAtomic() {
    Setup();
    PrepareShipwright(0, 0);
    std::string longName;
    for (int i = 0; i < 1010; ++i) longName += "Я";
    // Keep both token values valid UTF-8 and make S7 fit, but force S8's append over 4095 bytes.
    auto setLongList = [&](const char* name) {
        TextVariable* variable = NULL;
        for (unsigned int i = 0; i < g_textFormatter.m_variables.GetSize(); ++i) {
            if (_stricmp(g_textFormatter.m_variables.GetAt(i)->name.m_chars, name) == 0) {
                variable = g_textFormatter.m_variables.GetAt(i);
                break;
            }
        }
        Require(variable != NULL && variable->values != NULL && variable->values->GetSize() >= 1,
                "upgrade fixture variable missing");
        for (unsigned int i = 0; i < variable->values->GetSize(); ++i) {
            variable->values->SetAt(i, String(longName.c_str()));
        }
        variable->valuesAreUtf8 = true;
    };
    setLongList("UPGRADE");
    setLongList("UPGRADED");

    const int expectedCost = GetShipUpgradeCost(0, 0);
    Package3ASetInput({VK_ESCAPE});
    Shipwright screen(0, 0);
    screen.m_listener->m_activeButton = SHIPWRIGHT_BUTTON_SHIP;
    screen.Run();

    const Package3AEvent* first = Package3AFindLast("S7");
    const Package3AEvent* cost = Package3AFindLast("S8");
    const Package3AEvent* combined = Package3AFindLast("S7+S8");
    Require(first != NULL && first->formatted && !first->utf8Formatted,
            "S7 must be replayed through the legacy formatter after the UTF-8 chain fails");
    Require(cost != NULL && cost->formatted && !cost->utf8Formatted,
            "S8 failure must trigger a legacy replay of the entire chain");
    Require(combined != NULL && combined->formatted && !combined->utf8Formatted,
            "S7+S8 must publish the complete legacy fallback, never a partial UTF-8 prefix");
    Require(combined->text.find("The shipwright offers to upgrade your ship with ") == 0,
            "legacy rollback must restore the complete S7 prefix");
    Require(combined->text.find("Unfortunately, you need " + std::to_string(expectedCost) + " gold.") !=
                std::string::npos,
            "legacy rollback must append the complete S8 cost fragment");
    Require(combined->text.find("@UPGRADE") == std::string::npos &&
                combined->text.find("@UPGRADED") == std::string::npos,
            "legacy rollback must expand both selected upgrade ListIndex arguments");
}

void ShipwrightSaleConfirmation(bool cargo, bool crew, const char* expectedSource) {
    Setup();
    PrepareShipwright(100000, 0);
    g_shipTypes[ST_Sloop].maxCargo = 100;
    g_shipTypes[ST_Sloop].maxCrew = 60;
    if (cargo) g_player.stock[GT_Food] = 180;
    if (crew) g_player.crew = 120;
    Package3ASetInput({INPUT_KEY_REGION + SA_Sell, VK_ESCAPE});
    Shipwright screen(SHIPWRIGHT_NO_UPGRADE, 0);
    screen.m_listener->m_activeButton = SHIPWRIGHT_BUTTON_SHIP;
    screen.Run();
    Require(Package3AHas(expectedSource), "expected sale confirmation variant was not formatted");
    RequireUtf8Events();
}

void ShipwrightNumericLegacyFallback() {
    Setup();
    PrepareShipwright(100000, 0);
    DisableFormatterToken("NUM");
    Package3ASetInput({VK_ESCAPE});
    Shipwright screen(0, 0);
    screen.m_listener->m_activeButton = SHIPWRIGHT_BUTTON_SHIP;
    screen.Run();

    for (const char* source : {"Repair\n@NUM gold", "Sell\n@NUM gold", "Upgrade: @UPGRADE\n@NUM gold"}) {
        const Package3AEvent* event = Package3AFindLast(source);
        Require(event != NULL && event->formatted && !event->utf8Formatted,
                "failed UTF-8 button formatting must publish a legacy fallback");
    }

    bool repair = false, sell = false, upgrade = false;
    for (int i = 0; i < g_clickRegionCount; ++i) {
        repair |= g_clickRegionIds[i] == SA_Repair;
        sell |= g_clickRegionIds[i] == SA_Sell;
        upgrade |= g_clickRegionIds[i] == SA_Upgrade;
    }
    Require(repair && sell && upgrade,
            "legacy fallback must not suppress Repair/Sell/Upgrade click regions");
}

void ShipwrightSaleLegacyFallback() {
    Setup();
    PrepareShipwright(100000, 0);
    g_shipTypes[ST_Sloop].maxCargo = 100;
    g_shipTypes[ST_Sloop].maxCrew = 60;
    g_player.stock[GT_Food] = 180;
    DisableFormatterToken("NUM");
    const int messageBoxesBefore = g_package3ATestMessageBoxCount;
    const char* source =
        "Are you sure you want to sell this ship and dump @NUM tons of cargo?\n "
        "'Yes, I'm sure.'\n 'On second thought, no.'\n";
    Package3ASetInput({INPUT_KEY_REGION + SA_Sell, VK_ESCAPE});
    Shipwright screen(SHIPWRIGHT_NO_UPGRADE, 0);
    screen.m_listener->m_activeButton = SHIPWRIGHT_BUTTON_SHIP;
    screen.Run();

    const Package3AEvent* confirmation = Package3AFindLast(source);
    Require(confirmation != NULL && confirmation->formatted && !confirmation->utf8Formatted,
            "failed UTF-8 sale confirmation must publish the legacy fallback");
    Require(g_package3ATestMessageBoxCount == messageBoxesBefore + 1,
            "legacy fallback must still open the sale confirmation dialog");
    Require(g_player.nShips == 2,
            "the headless No response must leave the ship in the fleet");
}

void NameMetadata() {
    Setup();
    NameRecord record;
    LifecycleTest::SetRecord(record, std::string("\xCC\xE0\xF0\xE8\xFF", 5), NG_FEMALE, 1);
    const auto name = Utf8FormatName::TryCreate(record);
    Require(name.has_value(), "NameRecord bridge rejected a valid CP1251 female plural name");
    TextVariable* genericTest = new TextVariable;
    genericTest->kind = TTK_GENERIC;
    genericTest->name = "GENERIC_TEST";
    g_textFormatter.m_variables.Add(genericTest);
    Package3AAddNameMetadataTranslation(NG_FEMALE, 1, "Metadata: @GENERIC_TEST__FEMALE_PLURAL0");
    Utf8Text output;
    Require(g_textFormatter.FormatUtf8("@GENERIC_TEST", {*name}, &output),
            "typed name token failed to format");
    Require(output.Bytes().find("Metadata: Мария") != std::string::npos,
            "name bridge did not preserve the female/plural metadata used by catalogue lookup");
}

void Utf8WrapTruncate() {
    Setup();
    std::string text;
    for (int i = 0; i < 12; ++i) text += "Торговый корабль перевозит товары и припасы. ";
    strcpy(g_strBuffer, text.c_str());
    const int lines = WordWrap(28, 0);
    Require(lines > 1, "WordWrap did not wrap the multibyte UTF-8 paragraph");
    Utf8Text wrapped;
    Require(Utf8Text::TryCreate(g_strBuffer, wrapped), "WordWrap corrupted a UTF-8 code point");

    strcpy(g_strBuffer, text.c_str());
    const bool truncated = TruncateTextToWidth(100, NULL);
    Require(truncated, "TruncateTextToWidth did not truncate the long UTF-8 heading");
    Utf8Text shortened;
    Require(Utf8Text::TryCreate(g_strBuffer, shortened), "TruncateTextToWidth corrupted UTF-8");
}

void LegacyPath() {
    Setup();
    g_textFormatter.m_language = LANGUAGE_ENGLISH_US;
    g_textFormatter.m_stringTable = NULL;
    int stock[GOOD_TYPE_COUNT], prices[GOOD_TYPE_COUNT];
    FillMerchant(stock, prices);
    Package3ASetInput({VK_ESCAPE});
    TradeScreen screen(false, 0, TM_Merchant, stock, prices, TRADE_NO_PRIZE);
    screen.m_listener->m_activeButton = TRADE_BUTTON_BUY;
    screen.Run();
    const Package3AEvent* tip = Package3AFindLast("TradeScreen tooltip");
    Require(tip != NULL && tip->text.find("Buy") != std::string::npos,
            "non-Russian consumer path did not retain the legacy tooltip formatting");
}
}

int main(int argc, char** argv) {
    try {
        if (argc != 2) throw std::runtime_error("expected one test case name");
        const std::string name = argv[1];
        if (name == "trade_merchant_draw") TradeDrawMerchant();
        else if (name == "trade_loot_draw") TradeDrawLoot();
        else if (name == "trade_tooltips") TradeTooltips();
        else if (name == "shipwright_standard") ShipwrightStandard();
        else if (name == "shipwright_owned_upgrade") ShipwrightOwnedUpgrade();
        else if (name == "shipwright_unaffordable_cost") ShipwrightUnaffordableCost();
        else if (name == "shipwright_unaffordable_atomic") ShipwrightUnaffordableAtomic();
        else if (name == "shipwright_sale_both") ShipwrightSaleConfirmation(
            true, true,
            "Are you sure you want to sell this ship and dump @NUM tons of cargo and lose @NUM crew?\n "
            "'Yes, I'm sure.'\n 'On second thought, no.'\n");
        else if (name == "shipwright_sale_cargo_only") ShipwrightSaleConfirmation(
            true, false,
            "Are you sure you want to sell this ship and dump @NUM tons of cargo?\n "
            "'Yes, I'm sure.'\n 'On second thought, no.'\n");
        else if (name == "shipwright_sale_crew_only") ShipwrightSaleConfirmation(
            false, true,
            "Are you sure you want to sell this ship and lose @NUM crew?\n 'Yes, I'm sure.'\n "
            "'On second thought, no.'\n");
        else if (name == "shipwright_numeric_legacy_fallback") ShipwrightNumericLegacyFallback();
        else if (name == "shipwright_sale_legacy_fallback") ShipwrightSaleLegacyFallback();
        else if (name == "name_metadata") NameMetadata();
        else if (name == "utf8_wrap_truncate") Utf8WrapTruncate();
        else if (name == "legacy_behavior") LegacyPath();
        else throw std::runtime_error("unknown test case: " + name);
        std::cout << "PASS " << name << "\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAIL: " << error.what() << "\n";
        return 1;
    }
}
