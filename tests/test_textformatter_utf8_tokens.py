"""Production-source tests for the typed UTF-8 token formatter.

The harness includes the real TextFormat.h and compiles the exact production
TextFormatter::FormatUtf8 and StringTable::LookupUtf8 bodies. Only engine
container/string dependencies are replaced with small test doubles.
"""

import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]

STUBS = {
    "NiTArray.h": r"""
#pragma once
#include <vector>
template <class T>
class NiTArray {
public:
    unsigned int GetSize() const { return static_cast<unsigned int>(m_values.size()); }
    const T& GetAt(unsigned int index) const { return m_values.at(index); }
    unsigned int Add(const T& value) {
        m_values.push_back(value);
        return static_cast<unsigned int>(m_values.size() - 1);
    }
private:
    std::vector<T> m_values;
};
""",
    "core/String.h": r"""
#pragma once
#include <string>
class String {
public:
    String() : m_storage(), m_chars(m_storage.c_str()) {}
    explicit String(const char* value) : m_storage(value ? value : ""), m_chars(m_storage.c_str()) {}
    explicit String(const std::string& value) : m_storage(value), m_chars(m_storage.c_str()) {}
    String(const String& other) : m_storage(other.m_storage), m_chars(m_storage.c_str()) {}
    String& operator=(const String& other) {
        if (this != &other) {
            m_storage = other.m_storage;
            m_chars = m_storage.c_str();
        }
        return *this;
    }
    int Length() const { return static_cast<int>(m_storage.size()); }
    std::string m_storage;
    const char* m_chars;
};
""",
    "game/GameTypes.h": r"""
#pragma once
#include "core/String.h"
struct NameRecord {
    int gender;
    int plural;
    String text;
};
""",
}

HARNESS = r"""
#include <cstdio>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "core/TextFormat.h"
#include "core/Cp1251.h"
#include "core/Cp1252.h"

class CountingUtf8Map {
public:
    using Map = std::unordered_map<unsigned int, std::string>;
    unsigned int lookupCalls = 0;
    unsigned int lastLookupHash = 0;
    Map values;

    Map::const_iterator find(unsigned int hash) {
        ++lookupCalls;
        lastLookupHash = hash;
        return values.find(hash);
    }
    Map::const_iterator end() const { return values.end(); }
    void clear() { values.clear(); }
    void emplace(unsigned int hash, const std::string& value) { values.emplace(hash, value); }
};

class StringTable {
public:
    bool m_isUtf8Catalogue = true;
    CountingUtf8Map m_utf8Translations;
    bool LookupUtf8(unsigned int keyHash, Utf8Text* out);
};

__STRINGTABLE_LOOKUP__

TextFormatter::TextFormatter()
    : m_language(LANGUAGE_ENGLISH_US),
      m_stringTable(NULL),
      m_outputSize(0),
      m_output(NULL),
      m_tokenPrefix('@') {
}
TextFormatter::~TextFormatter() {}
String TextFormatter::GetLanguageCode() { return String(); }
void TextFormatter::GetStringTableName(int, String*) {}
void TextFormatter::SelectDefaultLanguage(bool) {}

__PRODUCTION_FUNCTION__

static int failures = 0;
static void Check(bool condition, const char* label) {
    std::printf("%s: %s\n", condition ? "ok" : "FAIL", label);
    failures += !condition;
}
static Utf8Text Text(const char* value) {
    Utf8Text result;
    if (!Utf8Text::TryCreate(value, result)) {
        std::printf("FAIL: invalid UTF-8 fixture: %s\n", value);
        failures++;
    }
    return result;
}
static std::string Bytes(const Utf8Text& value) { return std::string(value.Bytes()); }
static unsigned int Hash(std::string_view bytes) {
    unsigned int hash = 0;
    for (char byte : bytes) hash = hash * 33 + byte;
    return hash;
}
static void Put(StringTable& table, std::string_view key, const char* value) {
    table.m_utf8Translations.emplace(Hash(key), std::string(value));
}
static void SetVariable(TextVariable& variable, eTextTokenKind kind, const char* name) {
    variable.kind = kind;
    variable.name = String(name);
}
static bool IsSentinel(const Utf8Text& output) { return Bytes(output) == "unchanged output"; }
static void KeepSentinel(Utf8Text& output) { output = Text("unchanged output"); }

#if defined(PIRATES_LEGACY_CODEPAGE) && PIRATES_LEGACY_CODEPAGE == 1251

static void TestEveryTokenKindAndReordering() {
    TextFormatter formatter;
    formatter.m_language = LANGUAGE_ENGLISH_US;

    NiTArray<String> listValues;
    listValues.Add(String(std::string("\xEF\xE5\xF0\xE2\xFB\xE9"))); // первый, CP1251
    listValues.Add(String(std::string("\xE2\xF2\xEE\xF0\xEE\xE9"))); // второй, CP1251

    TextVariable number, string, character, list, generic, person, male, female, neuter;
    TextVariable malePlural, femalePlural, neuterPlural, singular, plural;
    SetVariable(number, TTK_NUMBER, "NUM");
    SetVariable(string, TTK_STRING, "STR");
    SetVariable(character, TTK_CHAR, "CHAR");
    SetVariable(list, TTK_LIST, "LIST");
    SetVariable(generic, TTK_GENERIC, "GEN");
    SetVariable(person, TTK_PERSON, "PER");
    SetVariable(male, TTK_MALE, "MALE");
    SetVariable(female, TTK_FEMALE, "FEMALE");
    SetVariable(neuter, TTK_NEUTER, "NEUTER");
    SetVariable(malePlural, TTK_MALE_PLURAL, "MP");
    SetVariable(femalePlural, TTK_FEMALE_PLURAL, "FP");
    SetVariable(neuterPlural, TTK_NEUTER_PLURAL, "NP");
    SetVariable(singular, TTK_SINGULAR, "SING");
    SetVariable(plural, TTK_PLURAL, "PLUR");
    list.values = &listValues;

    TextVariable* variables[] = {
        &number, &string, &character, &list, &generic, &person, &male, &female,
        &neuter, &malePlural, &femalePlural, &neuterPlural, &singular, &plural
    };
    for (TextVariable* variable : variables) formatter.m_variables.Add(variable);

    const std::vector<Utf8FormatArgument> arguments = {
        Utf8FormatArgument::Number(-3),
        Utf8FormatArgument::String(Text("Ёж café 🌍")),
        Utf8FormatArgument::Character(0x1F680),
        Utf8FormatArgument::ListIndex(1),
        Utf8FormatArgument::Name(Text("Группа"), NG_FEMALE, true),
        Utf8FormatArgument::Name(Text("Персона"), NG_MALE, true),
        Utf8FormatArgument::Name(Text("Мужчина"), NG_NEUTER, true),
        Utf8FormatArgument::Name(Text("Женщина"), NG_MALE, false),
        Utf8FormatArgument::Name(Text("Нечто"), NG_FEMALE, true),
        Utf8FormatArgument::Name(Text("Мужчины"), NG_MALE, false),
        Utf8FormatArgument::Name(Text("Женщины"), NG_FEMALE, false),
        Utf8FormatArgument::Name(Text("Нейтральные"), NG_NEUTER, false),
        Utf8FormatArgument::Name(Text("Единственное"), NG_NEUTER, true),
        Utf8FormatArgument::Name(Text("Множественное"), NG_MALE, false),
    };
    const std::string source =
        "@NUM|@STR|@CHAR|@LIST|@GEN|@PER|@MALE|@FEMALE|@NEUTER|@MP|@FP|@NP|@SING|@PLUR";
    const std::string direct =
        "-3|Ёж café 🌍|🚀|второй|Группа|Персона|Мужчина|Женщина|Нечто|Мужчины|Женщины|Нейтральные|Единственное|Множественное";

    Utf8Text output;
    Check(formatter.FormatUtf8(source, arguments, &output), "all fourteen token kinds format in English");
    Check(Bytes(output) == direct, "English path expands UTF-8 strings, names, CP1251 list values and Unicode scalars");

    StringTable table;
    formatter.m_language = 25;
    formatter.m_stringTable = &table;

    // Exact legacy-key bytes after token expansion. List values remain CP1251 here.
    const std::string expandedLegacy =
        "@__NUM0|@__STR0|@__CHAR1|\xE2\xF2\xEE\xF0\xEE\xE9|"
        "@GEN__FEMALE_PLURAL0|@PER__MALE1|@MALE__MALE2|@FEMALE__FEMALE3|"
        "@NEUTER__NEUTER4|@MP__MALE_PLURAL5|@FP__FEMALE_PLURAL6|"
        "@NP__NEUTER_PLURAL7|@SING__NEUTER8|@PLUR__MALE_PLURAL9";
    const char* translation =
        "[ @PLUR__NEUTER9 | @__CHAR1 | @FP__MALE6 | @GEN__MALE0 | "
        "@__NUM0 | @NP__FEMALE_PLURAL7 | @MALE__FEMALE2 | @__STR0 | "
        "@PER__FEMALE1 | @NEUTER__MALE4 | @FEMALE__MALE3 | @__CHAR1 | "
        "@MP__FEMALE_PLURAL5 | @SING__MALE8 | второй ]";
    Put(table, expandedLegacy, translation);

    Check(formatter.FormatUtf8(source, arguments, &output), "translated all-token format succeeds");
    const std::string expected =
        "[ Множественное | 🚀 | Женщины | Группа | -3 | Нейтральные | Мужчина | "
        "Ёж café 🌍 | Персона | Нечто | Женщина | 🚀 | Мужчины | Единственное | второй ]";
    Check(Bytes(output) == expected, "translation reorders/repeats arguments and accepts legacy gender-suffix variants");

    formatter.m_stringTable = nullptr;
    KeepSentinel(output);
    Check(formatter.FormatUtf8(source, arguments, &output), "non-English without a table expands directly");
    Check(Bytes(output) == direct, "no-table behavior does not require a translation lookup");
}

static void TestRealRussianCatalogueVarKey() {
    TextFormatter formatter;
    formatter.m_language = 25;
    StringTable table;
    formatter.m_stringTable = &table;

    NiTArray<String> nationalityValues;
    nationalityValues.Add(String(std::string("\xE8\xF1\xEF\xE0\xED\xF1\xEA\xE8\xE9")));
    nationalityValues.Add(String(std::string("\xE0\xED\xE3\xEB\xE8\xE9\xF1\xEA\xE8\xE9")));
    nationalityValues.Add(String(std::string("\xF4\xF0\xE0\xED\xF6\xF3\xE7\xF1\xEA\xE8\xE9")));
    nationalityValues.Add(String(std::string("\xE3\xEE\xEB\xEB\xE0\xED\xE4\xF1\xEA\xE8\xE9")));
    nationalityValues.Add(String(std::string("\xEF\xE8\xF0\xE0\xF2\xF1\xEA\xE8\xE9"))); // пиратский
    TextVariable nationality;
    SetVariable(nationality, TTK_LIST, "NATIONALITY");
    nationality.values = &nationalityValues;

    NiTArray<String> rankValues;
    rankValues.Add(String(std::string("\xC3\x2D\xED")));
    rankValues.Add(String(std::string("\xC3\x2D\xED")));
    rankValues.Add(String(std::string("\xCA\xE0\xEF\xE8\xF2\xE0\xED")));
    rankValues.Add(String(std::string("\xCC\xE0\xE9\xEE\xF0"))); // Майор
    TextVariable rank;
    SetVariable(rank, TTK_LIST, "RANK");
    rank.values = &rankValues;

    formatter.m_variables.Add(&nationality);
    formatter.m_variables.Add(&rank);

    const std::string source =
        "Your promotion to @NATIONALITY @RANK gains you little respect. ";
    const std::vector<Utf8FormatArgument> args = {
        Utf8FormatArgument::ListIndex(4),
        Utf8FormatArgument::ListIndex(3)
    };

    // strings.tsv row 0051D252, source_encoding=cp1251. The UTF-8 hash is 71130336.
    table.m_utf8Translations.emplace(
        0x0051D252u,
        "Повышение до звания «пиратский Майор» почти не прибавило вам уважения. ");
    table.m_utf8Translations.emplace(0x71130336u, "WRONG UTF-8-key translation");

    Utf8Text output;
    Check(Hash(std::string("Your promotion to \xEF\xE8\xF0\xE0\xF2\xF1\xEA\xE8\xE9 "
                           "\xCC\xE0\xE9\xEE\xF0 gains you little respect. ")) == 0x0051D252u,
          "catalogue fixture's CP1251 source hash is the recorded 0051D252");
    Check(formatter.FormatUtf8(source, args, &output), "real strings.tsv __VAR source formats");
    Check(Bytes(output) == "Повышение до звания «пиратский Майор» почти не прибавило вам уважения. ",
          "real CP1251 catalogue key resolves the Russian translation");
    Check(table.m_utf8Translations.lastLookupHash == 0x0051D252u,
          "formatter looks up the legacy CP1251 hash, not the UTF-8 hash");
}

static void TestUtf8BomListAndUnrepresentableLiteral() {
    TextFormatter formatter;
    TextVariable list;
    SetVariable(list, TTK_LIST, "LIST");
    NiTArray<String> values;
    values.Add(String("пиратский"));
    list.values = &values;
    list.valuesAreUtf8 = true;
    formatter.m_variables.Add(&list);

    Utf8Text output;
    Check(formatter.FormatUtf8("@LIST", {Utf8FormatArgument::ListIndex(0)}, &output),
          "UTF-8-BOM text.ini list entry is accepted as explicit UTF-8");
    Check(Bytes(output) == "пиратский", "UTF-8-BOM list values are not decoded as CP1251");

    TextVariable string;
    SetVariable(string, TTK_STRING, "STR");
    formatter.m_variables.Add(&string);
    StringTable table;
    formatter.m_language = 25;
    formatter.m_stringTable = &table;
    const unsigned int before = table.m_utf8Translations.lookupCalls;
    Check(formatter.FormatUtf8("Emoji 🌍: @STR",
          {Utf8FormatArgument::String(Text("Ёж"))}, &output),
          "unrepresentable UTF-8 source literal falls back instead of failing");
    Check(Bytes(output) == "Emoji 🌍: Ёж", "fallback resolves placeholders and preserves UTF-8");
    Check(table.m_utf8Translations.lookupCalls == before,
          "unrepresentable legacy source key skips catalogue lookup");
}

static void TestMissingEmptyAndSpecialCases() {
    TextFormatter formatter;
    formatter.m_language = 25;
    StringTable table;
    formatter.m_stringTable = &table;

    TextVariable string, number;
    SetVariable(string, TTK_STRING, "STR");
    SetVariable(number, TTK_NUMBER, "NUM");
    formatter.m_variables.Add(&string);
    formatter.m_variables.Add(&number);

    const std::vector<Utf8FormatArgument> args = {
        Utf8FormatArgument::String(Text("Ёлка")),
        Utf8FormatArgument::Number(42)
    };
    Utf8Text output;
    Check(formatter.FormatUtf8("@STR @NUM", args, &output), "missing translation falls back successfully");
    Check(Bytes(output) == "Ёлка 42", "missing translation resolves generated placeholders");

    Put(table, "@__STR0 @__NUM0", "");
    Check(formatter.FormatUtf8("@STR @NUM", args, &output), "empty translation is a successful result");
    Check(output.Empty(), "empty translation is not treated as missing");

    Put(table, "1", "one");
    Check(formatter.FormatUtf8("@NUM", {Utf8FormatArgument::Number(1)}, &output),
          "singular number formats");
    Check(Bytes(output) == "one", "number one remains literal in the lookup key");

    TextFormatter personFormatter;
    personFormatter.m_language = 25;
    personFormatter.m_stringTable = &table;
    TextVariable person;
    SetVariable(person, TTK_PERSON, "PER");
    personFormatter.m_variables.Add(&person);
    Put(table, "@PER0", "@PER__NEUTER0");
    Check(personFormatter.FormatUtf8("@PER",
          {Utf8FormatArgument::Name(Text("Нейтральное имя"), NG_NEUTER, false)}, &output),
          "neuter TTK_PERSON keeps the legacy no-suffix source placeholder");
    Check(Bytes(output) == "Нейтральное имя",
          "translated name placeholder may carry a recognized target-language suffix");
}

static void TestFailuresAreAtomic() {
    TextFormatter formatter;
    formatter.m_language = 25;
    StringTable table;
    formatter.m_stringTable = &table;

    NiTArray<String> badListValues;
    badListValues.Add(String(std::string("a\0b", 3)));
    TextVariable number, string, character, list, badList, person;
    SetVariable(number, TTK_NUMBER, "NUM");
    SetVariable(string, TTK_STRING, "STR");
    SetVariable(character, TTK_CHAR, "CHAR");
    SetVariable(list, TTK_LIST, "LIST");
    SetVariable(badList, TTK_LIST, "BAD");
    SetVariable(person, TTK_PERSON, "PER");
    list.values = &badListValues;
    badList.values = &badListValues;
    formatter.m_variables.Add(&number);
    formatter.m_variables.Add(&string);
    formatter.m_variables.Add(&character);
    formatter.m_variables.Add(&list);
    formatter.m_variables.Add(&badList);
    formatter.m_variables.Add(&person);

    Utf8Text output;
    KeepSentinel(output);
    const std::vector<Utf8FormatArgument> numeric = {Utf8FormatArgument::Number(7)};
    const std::vector<Utf8FormatArgument> stringArg = {Utf8FormatArgument::String(Text("строка"))};
    const std::vector<Utf8FormatArgument> badGender = {
        Utf8FormatArgument::Name(Text("имя"), static_cast<eNameGender>(99), false)
    };

    Check(!formatter.FormatUtf8("@NUM", {}, &output), "missing argument is rejected");
    Check(IsSentinel(output), "missing argument leaves output unchanged");
    Check(!formatter.FormatUtf8("@NUM", stringArg, &output), "argument type mismatch is rejected");
    Check(IsSentinel(output), "type mismatch leaves output unchanged");
    Check(!formatter.FormatUtf8("plain text", numeric, &output), "extra arguments are rejected");
    Check(IsSentinel(output), "extra arguments leave output unchanged");
    Check(!formatter.FormatUtf8("@UNKNOWN", {}, &output), "unknown token syntax is rejected");
    Check(IsSentinel(output), "unknown token leaves output unchanged");
    Check(!formatter.FormatUtf8("trailing @", {}, &output), "trailing token prefix is rejected");
    Check(IsSentinel(output), "trailing prefix leaves output unchanged");

    const std::string malformed("\xF0\x28\x8C\x28", 4);
    Check(!formatter.FormatUtf8(malformed, {}, &output), "malformed source UTF-8 is rejected");
    Check(IsSentinel(output), "malformed source leaves output unchanged");

    const std::string cp1251("\xCF\xF0", 2);
    Utf8Text invalidText;
    Check(!Utf8Text::TryCreate(cp1251, invalidText),
          "CP1251 bytes are not accepted as an explicit UTF-8 argument");
    Check(IsSentinel(output), "failed UTF-8 construction does not affect formatter output");

    Check(!formatter.FormatUtf8("@CHAR", {Utf8FormatArgument::Character(0xD800)}, &output),
          "surrogate character is rejected");
    Check(IsSentinel(output), "invalid scalar leaves output unchanged");
    Check(!formatter.FormatUtf8("@CHAR", {Utf8FormatArgument::Character(0x110000)}, &output),
          "out-of-range scalar is rejected");
    Check(!formatter.FormatUtf8("@CHAR", {Utf8FormatArgument::Character(0)}, &output),
          "NUL scalar is rejected");
    Check(IsSentinel(output), "invalid scalar values leave output unchanged");

    Check(!formatter.FormatUtf8("@LIST", {Utf8FormatArgument::ListIndex(1)}, &output),
          "out-of-range list index is rejected");
    Check(!formatter.FormatUtf8("@BAD", {Utf8FormatArgument::ListIndex(0)}, &output),
          "malformed legacy list text is rejected");
    Check(IsSentinel(output), "invalid list selections leave output unchanged");
    Check(!formatter.FormatUtf8("@PER", badGender, &output), "invalid name gender is rejected");
    Check(IsSentinel(output), "invalid name metadata leaves output unchanged");
    Check(!formatter.FormatUtf8("@NUM", numeric, nullptr), "null output is rejected");

    Put(table, "@__NUM0", "wrong @__NUM9");
    Check(!formatter.FormatUtf8("@NUM", numeric, &output), "out-of-range translated placeholder is rejected");
    Check(IsSentinel(output), "invalid translated placeholder leaves output unchanged");
    Put(table, "@__NUM0", "unfinished @");
    Check(!formatter.FormatUtf8("@NUM", numeric, &output), "malformed translated placeholder is rejected");
    Check(IsSentinel(output), "malformed translated placeholder leaves output unchanged");
    Put(table, "@__NUM0", "wrong @__STR0");
    Check(!formatter.FormatUtf8("@NUM", numeric, &output), "placeholder family mismatch is rejected");
    Check(IsSentinel(output), "placeholder family mismatch leaves output unchanged");
    Put(table, "@__NUM0", "wrong @__NUM01");
    Check(!formatter.FormatUtf8("@NUM", numeric, &output), "out-of-range multi-digit index is rejected");
    Check(IsSentinel(output), "multi-digit invalid placeholder leaves output unchanged");
}

#elif defined(PIRATES_LEGACY_CODEPAGE) && PIRATES_LEGACY_CODEPAGE == 1252

static void TestCp1252ListAndUndefinedBytes() {
    TextFormatter formatter;
    formatter.m_language = 25;
    StringTable table;
    formatter.m_stringTable = &table;

    NiTArray<String> values;
    values.Add(String(std::string("Caf\xE9")));
    TextVariable item;
    SetVariable(item, TTK_LIST, "ITEM");
    item.values = &values;
    formatter.m_variables.Add(&item);

    const std::string legacyKey("Caf\xE9");
    Put(table, legacyKey, "Café traduit");
    Utf8Text output;
    Check(formatter.FormatUtf8("@ITEM", {Utf8FormatArgument::ListIndex(0)}, &output),
          "CP1252 list item is decoded and translated");
    Check(Bytes(output) == "Café traduit", "CP1252 list output is valid UTF-8");
    Check(table.m_utf8Translations.lastLookupHash == Hash(legacyKey),
          "CP1252 source key preserves the original legacy byte");

    NiTArray<String> invalidValues;
    invalidValues.Add(String(std::string("\x81", 1)));
    TextVariable invalid;
    SetVariable(invalid, TTK_LIST, "INVALID");
    invalid.values = &invalidValues;
    formatter.m_variables.Add(&invalid);
    KeepSentinel(output);
    Check(!formatter.FormatUtf8("@INVALID", {Utf8FormatArgument::ListIndex(0)}, &output),
          "undefined CP1252 byte 0x81 is rejected");
    Check(IsSentinel(output), "undefined CP1252 byte leaves output unchanged");

    char32_t decoded = 0;
    Check(!Cp1252::DecodeByte(0x8D, &decoded), "undefined CP1252 byte 0x8D is rejected");
    Check(Cp1252::DecodeByte(0x80, &decoded) && decoded == 0x20AC,
          "CP1252 byte 0x80 decodes to the euro sign");
    unsigned char encoded = 0;
    Check(Cp1252::EncodeByte(0x20AC, &encoded) && encoded == 0x80,
          "CP1252 euro sign encodes to byte 0x80");
}

#endif

int main() {
#if defined(PIRATES_LEGACY_CODEPAGE) && PIRATES_LEGACY_CODEPAGE == 1251
    TestEveryTokenKindAndReordering();
    TestRealRussianCatalogueVarKey();
    TestUtf8BomListAndUnrepresentableLiteral();
    TestMissingEmptyAndSpecialCases();
    TestFailuresAreAtomic();
#elif defined(PIRATES_LEGACY_CODEPAGE) && PIRATES_LEGACY_CODEPAGE == 1252
    TestCp1252ListAndUndefinedBytes();
#else
#error Unsupported test code page
#endif
    return failures == 0 ? 0 : 1;
}
"""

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


class TextFormatterUtf8TokenTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        compiler = next(
            (shutil.which(name) for name in ("c++", "g++", "clang++") if shutil.which(name)),
            None,
        )
        if compiler is None:
            raise unittest.SkipTest("no C++ compiler available")

        formatter_source = (ROOT / "src/core/TextFormat.cpp").read_text(encoding="utf-8")
        formatter_marker = "bool TextFormatter::FormatUtf8("
        formatter = extract_cpp_definition(formatter_source, formatter_marker)

        table_source = (ROOT / "src/core/StringTable.cpp").read_text(encoding="utf-8")
        lookup_marker = "bool StringTable::LookupUtf8(unsigned int keyHash, Utf8Text* out) {"
        lookup = extract_cpp_definition(table_source, lookup_marker)

        cls.temp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.temp.cleanup)
        directory = Path(cls.temp.name)
        stub_root = directory / "stubs"
        for relative, contents in STUBS.items():
            path = stub_root / relative
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(contents, encoding="utf-8")

        driver = HARNESS.replace("__PRODUCTION_FUNCTION__", formatter).replace(
            "__STRINGTABLE_LOOKUP__", lookup
        )
        (directory / "harness.cpp").write_text(driver, encoding="utf-8")
        cls.executables = []
        for codepage in ("1251", "1252"):
            executable = directory / f"textformatter-utf8-{codepage}"
            build = subprocess.run(
                [
                    compiler, "-std=c++17", "-DPIRATES_MODERN", "-DPIRATES_LINUX", "-D__cdecl=",
                    f"-DPIRATES_LEGACY_CODEPAGE={codepage}", "-O1", "-w",
                    "-I", str(stub_root), "-I", str(ROOT / "src"),
                    str(directory / "harness.cpp"),
                    str(ROOT / "src/core/Utf8.cpp"),
                    str(ROOT / "src/core/Utf8Text.cpp"),
                    "-o", str(executable),
                ],
                capture_output=True,
                text=True,
                timeout=180,
            )
            if build.returncode != 0:
                raise AssertionError(
                    f"failed to compile production header/function with code page {codepage}:\n"
                    + build.stderr
                )
            cls.executables.append(executable)

    def test_production_typed_utf8_token_formatter_cp1251(self):
        result = subprocess.run(
            [str(self.executables[0])], capture_output=True, text=True, timeout=60
        )
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn("ok: formatter looks up the legacy CP1251 hash", result.stdout)
        self.assertIn("ok: translation reorders", result.stdout)

    def test_production_typed_utf8_token_formatter_cp1252(self):
        result = subprocess.run(
            [str(self.executables[1])], capture_output=True, text=True, timeout=60
        )
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn("ok: CP1252 list item is decoded and translated", result.stdout)
        self.assertIn("ok: undefined CP1252 byte 0x81 is rejected", result.stdout)


if __name__ == "__main__":
    unittest.main()
