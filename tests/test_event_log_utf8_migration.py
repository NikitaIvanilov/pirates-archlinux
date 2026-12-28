"""Production-linked regression tests for FormatLogbookEntry's typed UTF-8 migration."""

from __future__ import annotations

import re
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
EVENT_SOURCE = ROOT / "src/game/EventLog.cpp"
TEXT_FORMAT_SOURCE = ROOT / "src/core/TextFormat.cpp"
STRING_TABLE_SOURCE = ROOT / "src/core/StringTable.cpp"
TEXT_INI = ROOT / "localization/ru/text.ini"

EXPECTED_TOKEN_TYPES = {
    "MONTH": "__VAR",
    "NUM": "__NUM",
    "CITYNAME": "__PER",
    "NATION": "__VAR",
    "NATIONALITY": "__VAR",
    "ANATIONALITY": "__VAR",
    "SHIPTYPE": "__VAR",
    "RANK": "__VAR",
    "TOP10": "__MALE",
    "EVILNAME": "__MALE",
    "NPCNAME": "__MALE",
    "CHAR": "__CHAR",
    "APROP1": "__VAR",
    "APROP2": "__VAR",
    "SPEC": "__VAR",
    "BEAUTY": "__VAR",
    "RELATIVE": "__VAR",
}


def extract_cpp_definition(source: str, marker: str) -> str:
    start = source.find(marker)
    if start < 0:
        raise AssertionError(f"production definition not found: {marker}")
    opening = source.find("{", start)
    if opening < 0:
        raise AssertionError(f"opening brace not found: {marker}")

    depth = 0
    state = "code"
    escaped = False
    index = opening
    while index < len(source):
        char = source[index]
        following = source[index + 1] if index + 1 < len(source) else ""
        if state == "line_comment":
            if char == "\n":
                state = "code"
        elif state == "block_comment":
            if char == "*" and following == "/":
                state = "code"
                index += 1
        elif state in ("string", "character"):
            if escaped:
                escaped = False
            elif char == "\\":
                escaped = True
            elif (state == "string" and char == '"') or (
                state == "character" and char == "'"
            ):
                state = "code"
        else:
            if char == "/" and following == "/":
                state = "line_comment"
                index += 1
            elif char == "/" and following == "*":
                state = "block_comment"
                index += 1
            elif char == '"':
                state = "string"
            elif char == "'":
                state = "character"
            elif char == "{":
                depth += 1
            elif char == "}":
                depth -= 1
                if depth == 0:
                    return source[start:index + 1]
        index += 1
    raise AssertionError(f"closing brace not found: {marker}")


def parse_text_ini() -> dict[str, dict[str, object]]:
    text = TEXT_INI.read_bytes().decode("cp1251")
    sections: dict[str, dict[str, object]] = {}
    current = None
    for raw in text.splitlines():
        line = raw.strip()
        if line.startswith("[") and line.endswith("]"):
            current = line[1:-1]
            sections[current] = {"type": None, "values": []}
        elif current and "=" in line:
            key, value = (part.strip() for part in line.split("=", 1))
            if key.lower() == "type":
                sections[current]["type"] = value
            elif key.lower() == "value":
                sections[current]["values"].append(value)
    return sections


def cpp_string(value: str) -> str:
    encoded = value.encode("cp1251")
    return '"' + "".join(f"\\x{byte:02X}" for byte in encoded) + '"'


def hash33(data: bytes) -> int:
    # Match TextFormatter::FormatUtf8, which accumulates legacySourceKey as char.
    result = 0
    for byte in data:
        signed_byte = byte if byte < 0x80 else byte - 0x100
        result = (result * 33 + signed_byte) & 0xFFFFFFFF
    return result


STUBS = {
    "NiTArray.h": r"""
#pragma once
#include <vector>
template <class T>
class NiTArray {
public:
    unsigned int GetSize() const { return static_cast<unsigned int>(values.size()); }
    const T& GetAt(unsigned int index) const { return values.at(index); }
    T& GetAt(unsigned int index) { return values.at(index); }
    unsigned int Add(const T& value) {
        values.push_back(value);
        return static_cast<unsigned int>(values.size() - 1);
    }
private:
    std::vector<T> values;
};
""",
    "core/String.h": r"""
#pragma once
#include <string>
class String {
public:
    String() : storage(), m_chars(storage.c_str()) {}
    explicit String(const char* value) : storage(value ? value : ""), m_chars(storage.c_str()) {}
    explicit String(const std::string& value) : storage(value), m_chars(storage.c_str()) {}
    String(const String& other) : storage(other.storage), m_chars(storage.c_str()) {}
    String& operator=(const String& other) {
        if (this != &other) {
            storage = other.storage;
            m_chars = storage.c_str();
        }
        return *this;
    }
    int Length() const { return static_cast<int>(storage.size()); }
    std::string storage;
    const char* m_chars;
};
""",
    "game/GameTypes.h": r"""
#pragma once
#include "core/String.h"

struct NameRecord {
    int gender = 0;
    int plural = 0;
    String text;
};

enum {
    CITY_COUNT = 128, FLEET_SIZE = 8, TOP_PIRATE_COUNT = 10,
    TICKS_PER_MONTH = 6000,
    NATION_SLOTS = __NATION_SLOTS__,
    NATION_ADJECTIVE_LIST_COUNT = __NATION_ADJECTIVE_LIST_COUNT__,
    SPECIAL_ITEM_COUNT = __SPECIAL_ITEM_COUNT__,
    GOOD_TYPE_COUNT = __GOOD_TYPE_COUNT__,
    NPC_ADJECTIVE_LIST_COUNT = __NPC_ADJECTIVE_LIST_COUNT__,
    BEAUTY_LIST_COUNT = __BEAUTY_LIST_COUNT__,
    MONTH_LIST_COUNT = __MONTH_LIST_COUNT__,
    ORDINAL_LIST_COUNT = __ORDINAL_LIST_COUNT__,
    RANK_LIST_COUNT = __RANK_LIST_COUNT__,
    RELATIVE_LIST_COUNT = __RELATIVE_LIST_COUNT__,
    SHIP_TYPE_COUNT = __SHIP_TYPE_COUNT__,
    SPECIALIST_COUNT = __SPECIALIST_COUNT__,
    SHIP_UPGRADE_LIST_COUNT = __SHIP_UPGRADE_LIST_COUNT__,
    NM_All = -1, ANY_DISTANCE = -1, CF_Unreachable = -1
};

enum eCityType {
    CT_SpanishCity = 0, CT_EnglishCity = 1, CT_FrenchCity = 2, CT_DutchCity = 3,
    CT_PirateHaven = 4, CT_IndianVillage = 5, CT_JesuitMission = 6, CT_Settlement = 7
};

enum eLogEntryType {
    LE_ImmigrantsFlockingToCity = 3, LE_MalariaStruckCity = 4, LE_NewGovernorOutcome = 5,
    LE_PiratesAttackedCity = 6, LE_NationCapturedCity = 7, LE_HealthySugarCrop = 8,
    LE_IndiansAttackedCity = 9, LE_ReinforcementsArrive = 10, LE_GoldDiscoveredInCity = 12,
    LE_BountyOnPlayerInCity = 14, LE_PirateHunterFromCity = 15, LE_WarDeclared = 16,
    LE_TruceDeclared = 17, LE_PeaceTreatySigned = 18, LE_PeaceTreatyCanceled = 19,
    LE_NationOfferingPirateAmnesty = 20, LE_NationCapturedSettlement = 21,
    LE_PlayerAttackedShip = 32, LE_PlayerCapturedShip = 33, LE_PlayerSunkShip = 34,
    LE_PlayerVisitedCity = 35, LE_PlayerGotPromoted = 36, LE_PlayerGotItem = 37,
    LE_PlayerGotSpecialist = 38, LE_PlayerCapturedVillain = 39, LE_PlayerMetDaughter = 40,
    LE_PlayerDueledSuitor = 41, LE_PlayerRescuedDaughter = 42, LE_PlayerMarried = 43,
    LE_PlayerFoundTreasure = 44, LE_PlayerRescuedRelative = 45, LE_PlayerFoundLostCity = 46,
    LE_PlayerCapturedTown = 47, LE_PlayerDefeatedTopPirate = 48,
    LE_PlayerMaroonedOrImprisoned = 49, LE_PlayerDefeatedEvilCaptain = 50,
    LE_PlayerDefeatedMontalban = 51, LE_SpanishTreasureFleetGoingToCity = 64,
    LE_SilverTrainInCity = 65, LE_SmugglerGoingToCity = 66, LE_TopPirateBasedInCity = 67,
    LE_VillainSeenInCity = 68, LE_BountyOfferedForCharacter = 69
};

enum eMissionType {
    MT_PiratesAttackTown = 6, MT_NationAttacksTown = 7, MT_IndiansAttackTown = 9,
    MT_DeliverTreasure = 12, MT_DeliverMilitaryPayroll = 13, MT_DeliverGrain = 14,
    MT_ApprehendCriminal = 30, MT_DefeatRaymondo = 40, MT_DefeatMendoza = 41,
    MT_DefeatMontalban = 42
};

enum { NAT_Spanish = 0, NAT_English = 1, NAT_French = 2, NAT_Dutch = 3 };
""",
    "core/StringTable.h": r"""
#pragma once
#include <string>
#include <unordered_map>
#include "core/Utf8Text.h"

class StringTable {
public:
    bool m_isUtf8Catalogue = true;
    int lookupCalls = 0;
    std::unordered_map<unsigned int, std::string> m_utf8Translations;
    bool IsUtf8Catalogue() const { return m_isUtf8Catalogue; }
    bool LookupUtf8(unsigned int keyHash, Utf8Text* out);
};
""",
    "core/TextWrap.h": r"""
#pragma once
inline int WordWrap(int, int) { return 1; }
inline int WordWrapToThreeLines(int) { return 1; }
""",
    "core/Remarks.h": r"""
#pragma once
inline void OutputRemarkStringF(const char*, ...) {}
""",
    "game/GameGlobals.h": r"""
#pragma once
#include "core/TextFormat.h"
#include "core/StringTable.h"
#include "game/GameTypes.h"

struct LogEntry { int time = 0; int type = 0; };
struct CityStats { int type = 0; int xPosLo = 0; int yPosLo = 0; };
struct City { int daughterBeauty = 0; };
struct TopPirate { int baseCity = 0; };

extern TextFormatter g_textFormatter;
extern StringTable g_stringTable;
extern char g_strBuffer[4096];
extern bool g_bTalkLikeAPirateDay;
extern int g_eraStartYear;
extern LogEntry g_eventLog[32];
extern CityStats g_cityStats[CITY_COUNT];
extern City g_cities[CITY_COUNT];
extern TopPirate g_topPirates[TOP_PIRATE_COUNT];
extern NameRecord g_playerName;
extern NameRecord g_playerShipNames[FLEET_SIZE];
extern NameRecord g_cityNames[CITY_COUNT];
extern NameRecord g_topPirateNames[TOP_PIRATE_COUNT];
extern NameRecord g_evilNames[3];
extern NameRecord g_criminalNames[5];
int GetClosestCity(int x, int y, int nations, int distance, int flags);
""",
}

HARNESS_TEMPLATE = r"""
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "core/TextFormat.h"
#include "core/StringTable.h"
#include "game/GameGlobals.h"
#include "town/TavernUtf8Chain.h"
#include "core/Cp1251.h"
#include "core/Cp1252.h"

char g_strBuffer[4096] = {};
TextFormatter g_textFormatter;
StringTable g_stringTable;
bool g_bTalkLikeAPirateDay = false;
int g_eraStartYear = 1500;
LogEntry g_eventLog[32];
CityStats g_cityStats[CITY_COUNT];
City g_cities[CITY_COUNT];
TopPirate g_topPirates[TOP_PIRATE_COUNT];
NameRecord g_playerName;
NameRecord g_playerShipNames[FLEET_SIZE];
NameRecord g_cityNames[CITY_COUNT];
NameRecord g_topPirateNames[TOP_PIRATE_COUNT];
NameRecord g_evilNames[3];
NameRecord g_criminalNames[5];
static Utf8NamesCodec::Names g_utf8Names;

bool EnsureUtf8NamesInitialized() { return true; }
const Utf8NamesCodec::Names& GetUtf8Names() { return g_utf8Names; }

enum eLogbookImportance { LI_News = 0, LI_PlayerDeed = 1, LI_Montalban = 2 };
static const int BOUNTY_PRIVATEER_ANNOYS_GOVERNOR = 2;

int g_closestCalls = 0;
int GetClosestCity(int, int, int, int, int) { ++g_closestCalls; return 2; }

static std::vector<std::string> g_legacyOrder;
static int g_legacySetCalls = 0;
static int g_legacyAppendCalls = 0;

TextFormatter::TextFormatter()
    : m_language(LANGUAGE_RUSSIAN), m_stringTable(nullptr), m_outputSize(0),
      m_output(nullptr), m_tokenPrefix('@') {}
TextFormatter::~TextFormatter() {}
String TextFormatter::GetLanguageCode() { return String(); }
void TextFormatter::GetStringTableName(int, String*) {}
void TextFormatter::SelectDefaultLanguage(bool) {}

char* TextFormatter::SetTextArgs(const char* format, ...) {
    ++g_legacySetCalls;
    g_legacyOrder.emplace_back(std::string("SET:") + (format == nullptr ? "" : format));
    std::snprintf(g_strBuffer, sizeof(g_strBuffer), "LEGACY-SET:%s", format == nullptr ? "" : format);
    return g_strBuffer;
}
char* TextFormatter::AppendTextArgs(const char* format, ...) {
    ++g_legacyAppendCalls;
    g_legacyOrder.emplace_back(std::string("APPEND:") + (format == nullptr ? "" : format));
    const std::size_t length = std::strlen(g_strBuffer);
    if (length < sizeof(g_strBuffer)) {
        std::snprintf(g_strBuffer + length, sizeof(g_strBuffer) - length,
                      "|LEGACY-APPEND:%s", format == nullptr ? "" : format);
    }
    return g_strBuffer;
}

__STRINGTABLE_LOOKUP__
__FORMAT_UTF8_LITERAL__
__FORMAT_HELPERS__
__FORMAT_UTF8__

__EVENT_LOG_FUNCTION__

static int failures = 0;
static void Check(bool condition, const char* label) {
    std::printf("%s: %s\n", condition ? "ok" : "FAIL", label);
    failures += !condition;
}

static TextVariable tokenVariables[32];
static NiTArray<String> tokenLists[32];
static int tokenCount = 0;
static TextVariable* monthToken = nullptr;
static TextVariable* cityNameToken = nullptr;
static TextVariable* shipTypeToken = nullptr;
static TextVariable* top10Token = nullptr;

static void AddToken(const char* name, eTextTokenKind kind,
                     std::initializer_list<const char*> values = {}) {
    TextVariable& variable = tokenVariables[tokenCount];
    variable.kind = kind;
    variable.name = String(name);
    if (kind == TTK_LIST) {
        NiTArray<String>& list = tokenLists[tokenCount];
        for (const char* value : values) list.Add(String(value));
        variable.values = &list;
        variable.valuesAreUtf8 = false;
    }
    g_textFormatter.m_variables.Add(&variable);
    if (std::strcmp(name, "MONTH") == 0) monthToken = &variable;
    if (std::strcmp(name, "CITYNAME") == 0) cityNameToken = &variable;
    if (std::strcmp(name, "SHIPTYPE") == 0) shipTypeToken = &variable;
    if (std::strcmp(name, "TOP10") == 0) top10Token = &variable;
    ++tokenCount;
}

__TOKEN_SETUP__

static void SetName(NameRecord& name, int gender, const char* bytes) {
    name.gender = gender;
    name.plural = 0;
    name.text = String(bytes);
}

static void SetupNamesAndWorld() {
    for (int i = 0; i < CITY_COUNT; ++i) {
        SetName(g_cityNames[i], NG_FEMALE, __CITY_NAME__);
        g_utf8Names.cityNames[i] = "Гавана";
    }
    g_utf8Names.cityNames[1] = "Нассау";
    g_utf8Names.cityNames[2] = "Каракас";
    SetName(g_cityNames[1], NG_FEMALE, __CITY_NAME_1__);
    SetName(g_cityNames[2], NG_FEMALE, __CITY_NAME_2__);
    for (int i = 0; i < TOP_PIRATE_COUNT; ++i) SetName(g_topPirateNames[i], NG_MALE, __TOP_NAME__);
    for (int i = 0; i < 3; ++i) SetName(g_evilNames[i], NG_MALE, __EVIL_NAME__);
    for (int i = 0; i < 5; ++i) SetName(g_criminalNames[i], NG_MALE, __CRIMINAL_NAME__);
    g_cityStats[0].type = CT_SpanishCity;
    g_cityStats[1].type = CT_Settlement;
    g_cityStats[1].xPosLo = 11;
    g_cityStats[1].yPosLo = 22;
    g_cityStats[2].type = CT_Settlement;
    g_cities[0].daughterBeauty = 2;
    g_topPirates[0].baseCity = 1;
}

static void ResetLegacy() {
    g_legacyOrder.clear();
    g_legacySetCalls = 0;
    g_legacyAppendCalls = 0;
}

static int LegacyCalls() { return g_legacySetCalls + g_legacyAppendCalls; }

static void RunCase(const char* label, int eventType, int arg1, int arg2, int arg3,
                    int expectedImportance, const char* expectedText = nullptr) {
    g_eventLog[7].type = eventType;
    g_eventLog[7].time = 12 * TICKS_PER_MONTH;
    std::strcpy(g_strBuffer, "STALE-BUFFER");
    const int legacyBefore = LegacyCalls();
    const int lookupsBefore = g_stringTable.lookupCalls;
    int importance = -77;
    FormatLogbookEntry(arg1, 7, arg2, arg3, &importance);
    const std::string output(g_strBuffer);
    Check(LegacyCalls() == legacyBefore, label);
    Check(output.find("STALE-BUFFER") == std::string::npos && !output.empty(), "no stale or partial output");
    Check(importance == expectedImportance, "importance preserved for event branch");
    Check(g_stringTable.lookupCalls > lookupsBefore, "production UTF-8 formatter used for this event");
    if (expectedText != nullptr && *expectedText != '\0') {
        if (output.find(expectedText) == std::string::npos) {
            std::fprintf(stderr, "Event case [%s] expected substring=[%s] actual=[%s]\\\\n",
                         label, expectedText, output.c_str());
        }
        Check(output.find(expectedText) != std::string::npos, "event output contains its typed token/value");
    }
}

static void PutTranslation(unsigned int hash, const char* translation) {
    std::fprintf(stderr, "PutTranslation hash=%08X value=[%s]\\n", hash, translation);
    g_stringTable.m_utf8Translations[hash] = translation;
}

static void TestRussianTranslationAndLiteralPath(unsigned int dateHash, unsigned int immigrantsHash) {
    g_stringTable.m_utf8Translations.clear();
    std::fprintf(stderr, "Expected date hash=%08X immigrant hash=%08X\\n", dateHash, immigrantsHash);
    PutTranslation(dateHash, "В январе @__NUM0: ");
    PutTranslation(immigrantsHash, "Поселенцы стекаются в @CITYNAME__FEMALE0.");
    g_textFormatter.m_language = LANGUAGE_RUSSIAN;
    g_textFormatter.m_stringTable = &g_stringTable;
    g_stringTable.m_isUtf8Catalogue = true;
    g_bTalkLikeAPirateDay = false;
    ResetLegacy();

    g_eventLog[7].type = LE_ImmigrantsFlockingToCity;
    g_eventLog[7].time = 12 * TICKS_PER_MONTH;
    std::strcpy(g_strBuffer, "STALE-BUFFER");
    int importance = -1;
    FormatLogbookEntry(0, 7, 0, 0, &importance);
    const std::string russianActual(g_strBuffer);
    const std::string russianExpected = "В январе 1501: Поселенцы стекаются в " __CITY_UTF8__ ".";
    if (russianActual != russianExpected) {
        std::fprintf(stderr, "Russian record mismatch: expected=[%s] actual=[%s]\\n",
                     russianExpected.c_str(), russianActual.c_str());
    }
    Check(russianActual == russianExpected,
          "Russian UTF-8 translations and typed city name are resolved in one published record");
    Check(importance == LI_News && LegacyCalls() == 0, "Russian success does not enter legacy fallback");

    g_eventLog[7].type = LE_PlayerDefeatedMontalban;
    g_eventLog[7].time = 12 * TICKS_PER_MONTH;
    std::strcpy(g_strBuffer, "STALE-BUFFER");
    FormatLogbookEntry(0, 7, 0, 0, &importance);
    Check(std::string(g_strBuffer).find("Vanquished the Marquis Montalban!") != std::string::npos,
          "literal-only event fragment uses production FormatUtf8Literal path");
    Check(LegacyCalls() == 0, "literal-only Russian fragment publishes without legacy replay");
}

static void TestAllEventGroupsAndVariants() {
    g_textFormatter.m_language = LANGUAGE_RUSSIAN;
    g_textFormatter.m_stringTable = &g_stringTable;
    g_stringTable.m_isUtf8Catalogue = true;
    g_bTalkLikeAPirateDay = false;
    ResetLegacy();

#define CASE(label, type, a1, a2, a3, importance, needle) \
    RunCase(label, type, a1, a2, a3, importance, needle)

    CASE("immigrants", LE_ImmigrantsFlockingToCity, 0, 0, 0, LI_News, "Гавана");
    CASE("malaria", LE_MalariaStruckCity, 0, 0, 0, LI_News, "Гавана");
    CASE("governor disappears", LE_NewGovernorOutcome, 0, -1, 0, LI_News, "disappears");
    CASE("governor installed", LE_NewGovernorOutcome, 0, 0, 0, LI_News, "Governor");
    CASE("pirates attack city", LE_PiratesAttackedCity, 0, 0, 0, LI_News, "Гавана");
    CASE("nation captures city", LE_NationCapturedCity, 1, 0, 0, LI_News, "Англия");
    CASE("healthy crop", LE_HealthySugarCrop, 0, 0, 0, LI_News, "Гавана");
    CASE("indians attack", LE_IndiansAttackedCity, 0, 0, 0, LI_News, "Гавана");
    CASE("reinforcements", LE_ReinforcementsArrive, 0, 0, 0, LI_News, "Гавана");
    CASE("gold", LE_GoldDiscoveredInCity, 0, 0, 0, LI_News, "Гавана");
    CASE("bounty city", LE_BountyOnPlayerInCity, 0, 0, 0, LI_News, "Гавана");
    CASE("pirate hunter", LE_PirateHunterFromCity, 0, 0, 0, LI_News, "Гавана");

    CASE("war declared", LE_WarDeclared, 0x31, 0, 0, LI_News, "Англия");
    CASE("truce", LE_TruceDeclared, 0x31, 0, 0, LI_News, "Голландия");
    CASE("peace treaty", LE_PeaceTreatySigned, 0x31, 0, 0, LI_News, "Peace Treaty");
    CASE("peace canceled", LE_PeaceTreatyCanceled, 0x31, 0, 0, LI_News, "Peace Treaty");
    CASE("amnesty", LE_NationOfferingPirateAmnesty, 1, 0, 0, LI_News, "Англия");
    CASE("settlement captured", LE_NationCapturedSettlement, 1, 0, 0, LI_News, "Гавана");

    CASE("player attacked ship", LE_PlayerAttackedShip, (1 << 8) | 2, 0, 0, LI_News, "английский");
    CASE("captured pirate raiders", LE_PlayerCapturedShip, (1 << 8) | 2, 0, MT_PiratesAttackTown, LI_News, "Pirate raiders");
    CASE("captured invasion force", LE_PlayerCapturedShip, (1 << 8) | 2, 0, MT_NationAttacksTown, LI_News, "invasion force");
    CASE("captured canoe", LE_PlayerCapturedShip, (1 << 8) | 2, 0, MT_IndiansAttackTown, LI_News, "war canoe");
    CASE("captured treasure", LE_PlayerCapturedShip, (1 << 8) | 2, 0, MT_DeliverTreasure, LI_News, "treasure ship");
    CASE("captured payroll", LE_PlayerCapturedShip, (1 << 8) | 2, 0, MT_DeliverMilitaryPayroll, LI_News, "payroll courier");
    CASE("captured grain", LE_PlayerCapturedShip, (1 << 8) | 2, 0, MT_DeliverGrain, LI_News, "grain transport");
    CASE("captured generic ship", LE_PlayerCapturedShip, (1 << 8) | 2, 0, 99, LI_News, "английский");
    CASE("sank pirate raiders", LE_PlayerSunkShip, (1 << 8) | 2, 0, MT_PiratesAttackTown, LI_News, "Pirate raiders");
    CASE("sank invasion force", LE_PlayerSunkShip, (1 << 8) | 2, 0, MT_NationAttacksTown, LI_News, "invasion force");
    CASE("sank canoe", LE_PlayerSunkShip, (1 << 8) | 2, 0, MT_IndiansAttackTown, LI_News, "war canoe");
    CASE("sank treasure", LE_PlayerSunkShip, (1 << 8) | 2, 0, MT_DeliverTreasure, LI_News, "treasure ship");
    CASE("sank payroll", LE_PlayerSunkShip, (1 << 8) | 2, 0, MT_DeliverMilitaryPayroll, LI_News, "payroll courier");
    CASE("sank grain", LE_PlayerSunkShip, (1 << 8) | 2, 0, MT_DeliverGrain, LI_News, "grain transport");
    CASE("sank generic ship", LE_PlayerSunkShip, (1 << 8) | 2, 0, 99, LI_News, "английский");

    g_cityStats[0].type = CT_PirateHaven;
    CASE("visited haven", LE_PlayerVisitedCity, 0, 0, 0, LI_News, "haven");
    g_cityStats[0].type = CT_IndianVillage;
    CASE("visited village", LE_PlayerVisitedCity, 0, 0, 0, LI_News, "village");
    g_cityStats[0].type = CT_JesuitMission;
    CASE("visited mission", LE_PlayerVisitedCity, 0, 0, 0, LI_News, "mission");
    g_cityStats[0].type = CT_Settlement;
    CASE("visited settlement", LE_PlayerVisitedCity, 0, 0, 0, LI_News, "settlement");
    g_cityStats[0].type = CT_SpanishCity;
    CASE("visited town", LE_PlayerVisitedCity, 0, 0, 0, LI_News, "town");

    CASE("promoted rank", LE_PlayerGotPromoted, (1 << 4) | 2, 0, 0, LI_PlayerDeed, "Капитан");
    CASE("letter of marque", LE_PlayerGotPromoted, 1 << 4, 0, 0, LI_News, "Letter of Marque");
    CASE("plunder one nation", LE_PlayerGotPromoted, 1 << 4, 1, 0, LI_News, "испанский");
    CASE("plunder two nations", LE_PlayerGotPromoted, 1 << 4, 3, 0, LI_News, "and");
    CASE("plunder three nations", LE_PlayerGotPromoted, 1 << 4, 7, 0, LI_News, "ships");

    CASE("acquired prop1", LE_PlayerGotItem, 0, 0, 0, LI_News, "Acquired");
    CASE("acquired prop2", LE_PlayerGotItem, 0, 1, 0, LI_News, "Acquired");
    CASE("unsupported item variant remains date-only", LE_PlayerGotItem, 0, 2, 0, LI_News, nullptr);
    CASE("specialist", LE_PlayerGotSpecialist, 0, 0, 0, LI_News, "Recruited");

    CASE("captured criminal", LE_PlayerCapturedVillain, MT_ApprehendCriminal, 0, 0, LI_News, "Гавана");
    CASE("captured Raymondo", LE_PlayerCapturedVillain, MT_DefeatRaymondo, 0, 0, LI_PlayerDeed, "Raymondo");
    CASE("captured Mendoza", LE_PlayerCapturedVillain, MT_DefeatMendoza, 0, 0, LI_PlayerDeed, "Mendoza");
    CASE("captured Montalban", LE_PlayerCapturedVillain, MT_DefeatMontalban, 0, 0, LI_News, "Montalban");
    CASE("met daughter", LE_PlayerMetDaughter, 0, 0, 0, LI_News, "красивая");
    CASE("dueled suitor", LE_PlayerDueledSuitor, 0, 0, 0, LI_PlayerDeed, "Dueled");
    CASE("rescued daughter", LE_PlayerRescuedDaughter, 0, 0, 0, LI_PlayerDeed, "красивая");
    CASE("married daughter", LE_PlayerMarried, 0, 0, 0, LI_PlayerDeed, "красивая");
    CASE("found treasure", LE_PlayerFoundTreasure, 0, 1234, 0, LI_PlayerDeed, "1234");
    CASE("rescued relative", LE_PlayerRescuedRelative, 0, 0, 0, LI_PlayerDeed, "сестра");
    CASE("found lost city", LE_PlayerFoundLostCity, 0, 0, 0, LI_PlayerDeed, "lost treasure");
    CASE("sacked town", LE_PlayerCapturedTown, 0, -1, 0, LI_News, "Sacked");
    CASE("installed governor", LE_PlayerCapturedTown, 0, 1, 0, LI_News, "Governor");
    CASE("defeated top pirate", LE_PlayerDefeatedTopPirate, 0, 0, 0, LI_PlayerDeed, "Морган");
    CASE("marooned", LE_PlayerMaroonedOrImprisoned, -1, 0, 0, LI_News, "Marooned");
    CASE("imprisoned", LE_PlayerMaroonedOrImprisoned, 0, 0, 0, LI_News, "Гавана");
    CASE("defeated evil captain", LE_PlayerDefeatedEvilCaptain, 0, 0, 0, LI_News, "Pirate ship");
    CASE("defeated Montalban", LE_PlayerDefeatedMontalban, 0, 0, 0, LI_Montalban, "Montalban");

    CASE("treasure fleet", LE_SpanishTreasureFleetGoingToCity, 0, 0, 0, LI_News, "Гавана");
    CASE("silver train", LE_SilverTrainInCity, 0, 0, 0, LI_News, "Гавана");
    CASE("smuggler", LE_SmugglerGoingToCity, 1, 0, 0, LI_News, "английский");
    g_closestCalls = 0;
    CASE("top pirate base", LE_TopPirateBasedInCity, 0, 0, 0, LI_News, "near");
    Check(g_closestCalls == 1, "GetClosestCity is evaluated exactly once");

    CASE("evil name seen", LE_VillainSeenInCity, 0, MT_DefeatRaymondo, 0, LI_News, "Раймондо");
    CASE("criminal with character", LE_VillainSeenInCity, 0, MT_ApprehendCriminal, 'B', LI_News, "B.");
    CASE("criminal without character", LE_VillainSeenInCity, 0, MT_ApprehendCriminal, 0, LI_News, "Mr.");
    CASE("top pirate seen", LE_VillainSeenInCity, 0, 0, 0, LI_News, "Морган");
    CASE("privateer bounty", LE_BountyOfferedForCharacter, BOUNTY_PRIVATEER_ANNOYS_GOVERNOR,
         0, 1 << 8, LI_News, "privateer");
    CASE("criminal bounty", LE_BountyOfferedForCharacter, MT_ApprehendCriminal, 0, 0, LI_News, "Wanted");
    CASE("unknown bounty variant remains date-only", LE_BountyOfferedForCharacter, 99, 0, 0, LI_News, nullptr);

#undef CASE
}

static void TestLegacyGates() {
    const int savedLanguage = g_textFormatter.m_language;
    StringTable* savedTable = g_textFormatter.m_stringTable;
    const bool savedPirateDay = g_bTalkLikeAPirateDay;
    const bool savedCatalogue = g_stringTable.m_isUtf8Catalogue;

    const auto runLegacy = [](int language, bool pirateDay, bool validCatalogue, const char* label) {
        g_textFormatter.m_language = language;
        g_textFormatter.m_stringTable = &g_stringTable;
        g_bTalkLikeAPirateDay = pirateDay;
        g_stringTable.m_isUtf8Catalogue = validCatalogue;
        ResetLegacy();
        const int lookupsBefore = g_stringTable.lookupCalls;
        std::strcpy(g_strBuffer, "STALE-BUFFER");
        int importance = -1;
        g_eventLog[7].type = LE_ImmigrantsFlockingToCity;
        g_eventLog[7].time = 12 * TICKS_PER_MONTH;
        FormatLogbookEntry(0, 7, 0, 0, &importance);
        Check(g_legacySetCalls == 1 && g_legacyAppendCalls == 1, label);
        Check(g_stringTable.lookupCalls == lookupsBefore, "legacy gate bypasses UTF-8 formatter APIs");
        Check(std::string(g_strBuffer).find("LEGACY-SET:") == 0, "legacy route replaces stale text");
        Check(importance == LI_News, "legacy route preserves importance");
    };

    runLegacy(LANGUAGE_ENGLISH_US, false, true, "non-Russian locale stays legacy");
    runLegacy(LANGUAGE_RUSSIAN, true, true, "Pirate Day stays legacy");
    runLegacy(LANGUAGE_RUSSIAN, false, false, "non-UTF-8 catalogue stays legacy");

    g_textFormatter.m_language = LANGUAGE_RUSSIAN;
    g_textFormatter.m_stringTable = nullptr;
    g_bTalkLikeAPirateDay = false;
    ResetLegacy();
    const int lookupsBeforeMissingTable = g_stringTable.lookupCalls;
    std::strcpy(g_strBuffer, "STALE-BUFFER");
    int missingTableImportance = -1;
    g_eventLog[7].type = LE_ImmigrantsFlockingToCity;
    g_eventLog[7].time = 12 * TICKS_PER_MONTH;
    FormatLogbookEntry(0, 7, 0, 0, &missingTableImportance);
    Check(g_legacySetCalls == 1 && g_legacyAppendCalls == 1, "missing string table stays legacy");
    Check(g_stringTable.lookupCalls == lookupsBeforeMissingTable, "missing string table bypasses UTF-8 lookup");
    Check(missingTableImportance == LI_News, "missing string table preserves importance");

    g_textFormatter.m_language = savedLanguage;
    g_textFormatter.m_stringTable = savedTable;
    g_bTalkLikeAPirateDay = savedPirateDay;
    g_stringTable.m_isUtf8Catalogue = savedCatalogue;
}

static void TestAtomicFallbackAndNoGameplayReplay() {
    g_textFormatter.m_language = LANGUAGE_RUSSIAN;
    g_textFormatter.m_stringTable = &g_stringTable;
    g_stringTable.m_isUtf8Catalogue = true;
    g_bTalkLikeAPirateDay = false;

    // Fail the date prefix before any staged text can be published.
    monthToken->kind = TTK_CHAR;
    ResetLegacy();
    std::strcpy(g_strBuffer, "STALE-BUFFER");
    g_eventLog[7].type = LE_PlayerDefeatedMontalban;
    g_eventLog[7].time = 12 * TICKS_PER_MONTH;
    int importance = -1;
    FormatLogbookEntry(0, 7, 0, 0, &importance);
    Check(g_legacySetCalls == 1 && g_legacyAppendCalls == 1, "initial-fragment failure replays the whole record");
    Check(g_legacyOrder.size() == 2 && g_legacyOrder[0].find("SET:") == 0 &&
          g_legacyOrder[1].find("APPEND:") == 0, "whole-record fallback preserves text call order");
    Check(std::string(g_strBuffer).find("LEGACY-SET:") == 0 &&
          std::string(g_strBuffer).find("LEGACY-APPEND:") != std::string::npos,
          "initial-fragment failure publishes no staged prefix or stale bytes");
    Check(importance == LI_Montalban, "initial fallback does not alter Montalban importance");
    monthToken->kind = TTK_LIST;

    // Fail a later event fragment after a valid date prefix has been staged.
    cityNameToken->kind = TTK_NUMBER;
    ResetLegacy();
    std::strcpy(g_strBuffer, "STALE-BUFFER");
    g_eventLog[7].type = LE_PlayerAttackedShip;
    g_eventLog[7].time = 12 * TICKS_PER_MONTH;
    importance = -1;
    const int lookupsBefore = g_stringTable.lookupCalls;
    FormatLogbookEntry((1 << 8) | 2, 7, 0, 0, &importance);
    Check(g_legacySetCalls == 1 && g_legacyAppendCalls == 1, "later-fragment failure replays date and event");
    Check(g_stringTable.lookupCalls == lookupsBefore + 1, "date succeeded before the later formatter failure");
    Check(std::string(g_strBuffer).find("LEGACY-SET:") == 0 &&
          std::string(g_strBuffer).find("LEGACY-APPEND:") != std::string::npos,
          "later-fragment failure does not expose a partial UTF-8 record");
    Check(importance == LI_News, "later fallback preserves event importance");
    cityNameToken->kind = TTK_PERSON;

    // Game logic used to produce arguments must not be evaluated again by text fallback.
    top10Token->kind = TTK_NUMBER;
    ResetLegacy();
    g_closestCalls = 0;
    std::strcpy(g_strBuffer, "STALE-BUFFER");
    g_eventLog[7].type = LE_TopPirateBasedInCity;
    g_eventLog[7].time = 12 * TICKS_PER_MONTH;
    FormatLogbookEntry(0, 7, 0, 0, &importance);
    Check(g_closestCalls == 1, "formatting fallback does not replay GetClosestCity");
    Check(g_legacySetCalls == 1 && g_legacyAppendCalls == 1, "top-pirate chain fallback remains atomic");
    top10Token->kind = TTK_MALE;
}

int main() {
    AddAllTokens();
    SetupNamesAndWorld();
    g_textFormatter.m_language = LANGUAGE_RUSSIAN;
    g_textFormatter.m_stringTable = &g_stringTable;
    g_stringTable.m_isUtf8Catalogue = true;
    g_bTalkLikeAPirateDay = false;

    TestRussianTranslationAndLiteralPath(__DATE_HASH__, __IMMIGRANTS_HASH__);
    TestAllEventGroupsAndVariants();
    std::printf("all event groups and variants exercised\\n");
    TestLegacyGates();
    TestAtomicFallbackAndNoGameplayReplay();

    std::printf("%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
"""


def parse_text_ini() -> dict[str, dict[str, object]]:
    text = TEXT_INI.read_bytes().decode("cp1251")
    sections: dict[str, dict[str, object]] = {}
    current = None
    for raw in text.splitlines():
        line = raw.strip()
        if line.startswith("[") and line.endswith("]"):
            current = line[1:-1]
            sections[current] = {"type": None, "values": []}
        elif current and "=" in line:
            key, value = (part.strip() for part in line.split("=", 1))
            if key.lower() == "type":
                sections[current]["type"] = value
            elif key.lower() == "value":
                sections[current]["values"].append(value)
    return sections


def cpp_string(value: str) -> str:
    return '"' + "".join(f"\\x{byte:02X}" for byte in value.encode("cp1251")) + '"'


def hash33(data: bytes) -> int:
    # Mirror the production C++ loop over char, including sign extension on Linux.
    value = 0
    for byte in data:
        signed_byte = byte if byte < 0x80 else byte - 0x100
        value = (value * 33 + signed_byte) & 0xFFFFFFFF
    return value


class EventLogUtf8MigrationTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        compiler = next(
            (shutil.which(name) for name in ("c++", "g++", "clang++") if shutil.which(name)),
            None,
        )
        if compiler is None:
            raise unittest.SkipTest("no C++ compiler available")

        event_source = EVENT_SOURCE.read_text(encoding="utf-8")
        cls.event_function = extract_cpp_definition(event_source, "void FormatLogbookEntry(")
        text_format = TEXT_FORMAT_SOURCE.read_text(encoding="utf-8")
        string_table = STRING_TABLE_SOURCE.read_text(encoding="utf-8")

        format_literal = extract_cpp_definition(
            text_format,
            "bool TextFormatter::FormatUtf8Literal(std::string_view source, Utf8Text* output) const {",
        )
        format_tokens = extract_cpp_definition(text_format, "bool TextFormatter::FormatUtf8(")
        helpers = "\n\n".join((
            extract_cpp_definition(text_format, "static const char* GenderSuffix(int gender, bool plural) {"),
            extract_cpp_definition(text_format, "static const char* NamePlaceholderSuffix(int kind, const NameRecord* record) {"),
        ))
        lookup = extract_cpp_definition(
            string_table,
            "bool StringTable::LookupUtf8(unsigned int keyHash, Utf8Text* out) {",
        )
        # Add a test-only counter while retaining the complete production lookup body.
        lookup = lookup.replace(
            "bool StringTable::LookupUtf8(unsigned int keyHash, Utf8Text* out) {",
            "bool StringTable::LookupUtf8(unsigned int keyHash, Utf8Text* out) {\n    ++lookupCalls; std::fprintf(stderr, \"LookupUtf8 hash=%08X\\\\n\", keyHash);",
            1,
        )

        sections = parse_text_ini()
        source_tokens = set(re.findall(r"@([A-Z][A-Z0-9_]*)", cls.event_function))
        for token in source_tokens:
            if token not in sections:
                raise AssertionError(f"EventLog token @{token} has no text.ini section")
        for token, expected in EXPECTED_TOKEN_TYPES.items():
            actual = sections.get(token, {}).get("type")
            if actual != expected:
                raise AssertionError(f"Unexpected text.ini token type for @{token}: {actual!r} != {expected!r}")
        if not source_tokens.issubset(EXPECTED_TOKEN_TYPES):
            raise AssertionError(f"Add explicit expected token types: {sorted(source_tokens - set(EXPECTED_TOKEN_TYPES))}")

        setup = []
        cpp_kinds = {
            "__NUM": "TTK_NUMBER",
            "__CHAR": "TTK_CHAR",
            "__VAR": "TTK_LIST",
            "__PER": "TTK_PERSON",
            "__MALE": "TTK_MALE",
        }
        for token in sorted(source_tokens):
            section = sections[token]
            kind = cpp_kinds[section["type"]]
            values = section["values"]
            if kind == "TTK_LIST":
                setup.append(
                    f'    AddToken("{token}", {kind}, {{' +
                    ", ".join(cpp_string(value) for value in values) + "});"
                )
            else:
                setup.append(f'    AddToken("{token}", {kind});')
        # The test-only chain's accepted token domains use the exact list sizes
        # from this repository's current Russian text.ini.
        get_count = lambda token: len(sections.get(token, {}).get("values", []))
        constants = {
            "NATION_SLOTS": get_count("NATIONALITY"),
            "NATION_ADJECTIVE_LIST_COUNT": get_count("NATION"),
            "SPECIAL_ITEM_COUNT": max(get_count("APROP1"), get_count("APROP2")),
            "GOOD_TYPE_COUNT": get_count("ITEM"),
            "NPC_ADJECTIVE_LIST_COUNT": get_count("NPCADJECTIVE"),
            "BEAUTY_LIST_COUNT": get_count("BEAUTY"),
            "MONTH_LIST_COUNT": get_count("MONTH"),
            "ORDINAL_LIST_COUNT": get_count("ORDINAL"),
            "RANK_LIST_COUNT": get_count("RANK"),
            "RELATIVE_LIST_COUNT": get_count("RELATIVE"),
            "SHIP_TYPE_COUNT": get_count("SHIPTYPE"),
            "SPECIALIST_COUNT": get_count("SPEC"),
            "SHIP_UPGRADE_LIST_COUNT": max(get_count("UPGRADE"), get_count("UPGRADED")),
        }
        stub_root = Path(tempfile.mkdtemp(prefix="event-log-utf8-")) / "stubs"
        cls.temp_root = stub_root.parent
        cls.addClassCleanup(lambda: __import__("shutil").rmtree(cls.temp_root, ignore_errors=True))
        for relative, template in STUBS.items():
            path = stub_root / relative
            path.parent.mkdir(parents=True, exist_ok=True)
            if relative == "game/GameTypes.h":
                for name, value in constants.items():
                    template = template.replace(f"__{name}__", str(value))
            path.write_text(template, encoding="utf-8")

        driver = HARNESS_TEMPLATE
        driver = driver.replace("__STRINGTABLE_LOOKUP__", lookup)
        driver = driver.replace("__FORMAT_UTF8_LITERAL__", format_literal)
        driver = driver.replace("__FORMAT_HELPERS__", helpers)
        driver = driver.replace("__FORMAT_UTF8__", format_tokens)
        driver = driver.replace("__EVENT_LOG_FUNCTION__", cls.event_function)
        driver = driver.replace("__TOKEN_SETUP__", "static void AddAllTokens() {\n" + "\n".join(setup) + "\n}")
        date_key = sections["MONTH"]["values"][0].encode("cp1251") + b" @__NUM0: "
        event_key = b"Immigrants are flocking to @CITYNAME__FEMALE0."
        driver = driver.replace("__DATE_HASH__", f"0x{hash33(date_key):08X}u")
        driver = driver.replace("__IMMIGRANTS_HASH__", f"0x{hash33(event_key):08X}u")
        driver = driver.replace("__CITY_NAME__", cpp_string("Гавана"))
        driver = driver.replace("__CITY_NAME_1__", cpp_string("Нассау"))
        driver = driver.replace("__CITY_NAME_2__", cpp_string("Каракас"))
        driver = driver.replace("__TOP_NAME__", cpp_string("Морган"))
        driver = driver.replace("__EVIL_NAME__", cpp_string("Раймондо"))
        driver = driver.replace("__CRIMINAL_NAME__", cpp_string("Кидд"))
        driver = driver.replace("__CITY_UTF8__", '"Гавана"')

        (cls.temp_root / "harness.cpp").write_text(driver, encoding="utf-8")
        cls.executable = cls.temp_root / "event-log-utf8"
        build = subprocess.run(
            [
                compiler, "-std=c++17", "-DPIRATES_MODERN", "-DPIRATES_LINUX",
                "-D__cdecl=", "-DPIRATES_LEGACY_CODEPAGE=1251", "-O1", "-w",
                "-I", str(stub_root), "-I", str(ROOT / "src"),
                str(cls.temp_root / "harness.cpp"),
                str(ROOT / "src/core/Utf8.cpp"),
                str(ROOT / "src/core/Utf8Text.cpp"),
                str(ROOT / "src/core/Utf8FormatName.cpp"),
                "-o", str(cls.executable),
            ],
            capture_output=True, text=True, timeout=180,
        )
        if build.returncode != 0:
            raise AssertionError("failed to compile EventLog with the production formatter:\n" + build.stderr)

    def test_exactly_75_production_formatter_operations_are_staged(self):
        switch_body = self.event_function[self.event_function.index("*pImportance = LI_News;"):]
        self.assertEqual(len(re.findall(r"(?m)^\s*EVENT_LOG_SET_TEXT\s*\(", switch_body)), 1)
        self.assertEqual(len(re.findall(r"(?m)^\s*EVENT_LOG_APPEND_TEXT\s*\(", switch_body)), 74)
        chain = (ROOT / "src/town/TownUtf8Chain.h").read_text(encoding="utf-8")
        self.assertIn("FormatUtf8Literal(source", chain)
        self.assertIn("g_textFormatter.FormatUtf8(source", chain)

    def test_production_event_log_and_formatter_runtime(self):
        result = subprocess.run(
            [str(self.executable)], capture_output=True, text=True, timeout=60
        )
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn("Russian UTF-8 translations and typed city name", result.stdout)
        self.assertIn("all event groups", result.stdout or "event groups")
        self.assertIn("initial-fragment failure", result.stdout)
        self.assertIn("later-fragment failure", result.stdout)
        self.assertIn("Pirate Day stays legacy", result.stdout)


if __name__ == "__main__":
    unittest.main()
