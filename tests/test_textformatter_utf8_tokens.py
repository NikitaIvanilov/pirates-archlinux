"""Production-body tests for the typed UTF-8 token formatter.

The harness compiles the exact FormatUtf8 and StringTable::LookupUtf8 definitions
from the production translation units against small game-container test doubles.
"""

import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]

HARNESS = r"""
#include <cstdio>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "core/Utf8Text.h"
#include "core/Cp1251.h"

static constexpr int LANGUAGE_ENGLISH_US = 6;

enum eTextTokenKind {
    TTK_NUMBER = 0, TTK_STRING = 1, TTK_CHAR = 2, TTK_LIST = 3,
    TTK_GENERIC = 4, TTK_PERSON = 5, TTK_MALE = 6, TTK_FEMALE = 7,
    TTK_NEUTER = 8, TTK_MALE_PLURAL = 9, TTK_FEMALE_PLURAL = 10,
    TTK_NEUTER_PLURAL = 11, TTK_SINGULAR = 12, TTK_PLURAL = 13,
};
enum eNameGender { NG_MALE = 0, NG_FEMALE = 1, NG_NEUTER = 2 };

class String {
public:
    String() : m_storage(), m_chars(m_storage.c_str()) {}
    explicit String(const char* value) : m_storage(value ? value : ""), m_chars(m_storage.c_str()) {}
    explicit String(const std::string& value) : m_storage(value), m_chars(m_storage.c_str()) {}
    String(const String& other) : m_storage(other.m_storage), m_chars(m_storage.c_str()) {}
    String& operator=(const String& other) {
        m_storage = other.m_storage;
        m_chars = m_storage.c_str();
        return *this;
    }
    int Length() const { return static_cast<int>(m_storage.size()); }
    std::string m_storage;
    const char* m_chars;
};

template <class T>
class NiTArray {
public:
    unsigned int GetSize() const { return static_cast<unsigned int>(m_values.size()); }
    const T& GetAt(unsigned int index) const { return m_values.at(index); }
    void Add(const T& value) { m_values.push_back(value); }
private:
    std::vector<T> m_values;
};

struct TextVariable {
    TextVariable(eTextTokenKind tokenKind, const char* tokenName)
        : kind(tokenKind), name(tokenName), values(nullptr) {}
    eTextTokenKind kind;
    String name;
    NiTArray<String>* values;
};

class Utf8FormatArgument {
public:
    enum eKind { UFA_NUMBER, UFA_STRING, UFA_CHARACTER, UFA_LIST_INDEX, UFA_NAME };
    static Utf8FormatArgument Number(int value) {
        Utf8FormatArgument a; a.m_kind = UFA_NUMBER; a.m_number = value; return a;
    }
    static Utf8FormatArgument String(const Utf8Text& value) {
        Utf8FormatArgument a; a.m_kind = UFA_STRING; a.m_text = value; return a;
    }
    static Utf8FormatArgument Character(char32_t value) {
        Utf8FormatArgument a; a.m_kind = UFA_CHARACTER; a.m_character = value; return a;
    }
    static Utf8FormatArgument ListIndex(std::size_t value) {
        Utf8FormatArgument a; a.m_kind = UFA_LIST_INDEX; a.m_listIndex = value; return a;
    }
    static Utf8FormatArgument Name(const Utf8Text& value, eNameGender gender, bool plural) {
        Utf8FormatArgument a; a.m_kind = UFA_NAME; a.m_text = value; a.m_gender = gender; a.m_plural = plural; return a;
    }

    // These fields mirror the private production representation; the extracted
    // production member function is a friend of this type in TextFormat.h.
    eKind m_kind = UFA_NUMBER;
    int m_number = 0;
    std::size_t m_listIndex = 0;
    char32_t m_character = 0;
    Utf8Text m_text;
    eNameGender m_gender = NG_NEUTER;
    bool m_plural = false;
};

class CountingUtf8Map {
public:
    using Map = std::unordered_map<unsigned int, std::string>;
    mutable unsigned int lookupCalls = 0;
    Map values;
    Map::const_iterator find(unsigned int keyHash) const {
        ++lookupCalls;
        return values.find(keyHash);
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

class TextFormatter {
public:
    int m_language = LANGUAGE_ENGLISH_US;
    StringTable* m_stringTable = nullptr;
    char m_tokenPrefix = '@';
    NiTArray<TextVariable*> m_variables;

    bool FormatUtf8(std::string_view source,
                    const std::vector<Utf8FormatArgument>& arguments,
                    Utf8Text* output) const;
};

__PRODUCTION_FUNCTION__

static int failures = 0;
static void Check(bool condition, const char* label) {
    std::printf("%s: %s\n", condition ? "ok" : "FAIL", label);
    failures += !condition;
}
static Utf8Text Text(const char* value) {
    Utf8Text result;
    if (!Utf8Text::TryCreate(value, result)) {
        std::printf("FAIL: test fixture must be valid UTF-8: %s\n", value);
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
static void KeepSentinel(Utf8Text& output) { output = Text("unchanged output"); }
static bool IsSentinel(const Utf8Text& output) { return Bytes(output) == "unchanged output"; }

static void TestEveryTokenKindAndReordering() {
    TextFormatter formatter;
    formatter.m_language = LANGUAGE_ENGLISH_US;

    NiTArray<String> listValues;
    listValues.Add(String("\xEF\xE5\xF0\xE2\xFB\xE9")); // первый, Windows-1251
    listValues.Add(String("\xE2\xF2\xEE\xF0\xEE\xE9")); // второй, Windows-1251

    TextVariable number(TTK_NUMBER, "NUM");
    TextVariable string(TTK_STRING, "STR");
    TextVariable character(TTK_CHAR, "CHAR");
    TextVariable list(TTK_LIST, "LIST");
    list.values = &listValues;
    TextVariable generic(TTK_GENERIC, "GEN");
    TextVariable person(TTK_PERSON, "PER");
    TextVariable male(TTK_MALE, "MALE");
    TextVariable female(TTK_FEMALE, "FEMALE");
    TextVariable neuter(TTK_NEUTER, "NEUTER");
    TextVariable malePlural(TTK_MALE_PLURAL, "MP");
    TextVariable femalePlural(TTK_FEMALE_PLURAL, "FP");
    TextVariable neuterPlural(TTK_NEUTER_PLURAL, "NP");
    TextVariable singular(TTK_SINGULAR, "SING");
    TextVariable plural(TTK_PLURAL, "PLUR");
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
    Check(Bytes(output) == direct, "English path expands typed UTF-8 strings, names, list values and Unicode scalars");

    StringTable table;
    formatter.m_language = 25;
    formatter.m_stringTable = &table;
    const std::string expanded =
        "@__NUM0|@__STR0|@__CHAR1|второй|@GEN__FEMALE_PLURAL0|@PER__MALE1|"
        "@MALE__MALE2|@FEMALE__FEMALE3|@NEUTER__NEUTER4|@MP__MALE_PLURAL5|"
        "@FP__FEMALE_PLURAL6|@NP__NEUTER_PLURAL7|@SING__NEUTER8|@PLUR__MALE_PLURAL9";
    const char* translation =
        "[ @PLUR__MALE_PLURAL9 | @__CHAR1 | @FP__FEMALE_PLURAL6 | @GEN__FEMALE_PLURAL0 | "
        "@__NUM0 | @NP__NEUTER_PLURAL7 | @MALE__MALE2 | @__STR0 | @PER__MALE1 | "
        "@NEUTER__NEUTER4 | @FEMALE__FEMALE3 | @__CHAR1 | @MP__MALE_PLURAL5 | "
        "@SING__NEUTER8 | @__LIST0 ]";
    // Include a literal list value in the translated source; LIST itself has no placeholder.
    std::string translationWithList = translation;
    const std::string listMarker = "@__LIST0";
    translationWithList.replace(translationWithList.find(listMarker), listMarker.size(), "второй");
    Put(table, expanded, translationWithList.c_str());

    Check(formatter.FormatUtf8(source, arguments, &output), "translated all-token format succeeds");
    const std::string expected =
        "[ Множественное | 🚀 | Женщины | Группа | -3 | Нейтральные | Мужчина | Ёж café 🌍 | "
        "Персона | Нечто | Женщина | 🚀 | Мужчины | Единственное | второй ]";
    Check(Bytes(output) == expected, "translation can reorder and repeat generated placeholders");

    formatter.m_stringTable = nullptr;
    KeepSentinel(output);
    Check(formatter.FormatUtf8(source, arguments, &output), "non-English without a table expands directly");
    Check(Bytes(output) == direct, "no-table behavior does not require a translation lookup");
}

static void TestMissingEmptyAndSpecialCases() {
    TextFormatter formatter;
    formatter.m_language = 25;
    StringTable table;
    formatter.m_stringTable = &table;

    TextVariable string(TTK_STRING, "STR");
    TextVariable number(TTK_NUMBER, "NUM");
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
    Check(output.Empty(), "empty translation is preserved rather than treated as missing");

    Put(table, "1", "one");
    const std::vector<Utf8FormatArgument> one = {Utf8FormatArgument::Number(1)};
    Check(formatter.FormatUtf8("@NUM", one, &output), "singular number formats");
    Check(Bytes(output) == "one", "number one remains literal in the lookup key");

    TextFormatter personFormatter;
    personFormatter.m_language = 25;
    personFormatter.m_stringTable = &table;
    TextVariable person(TTK_PERSON, "PER");
    personFormatter.m_variables.Add(&person);
    Put(table, "@PER0", "@PER0");
    const std::vector<Utf8FormatArgument> neutralPerson = {
        Utf8FormatArgument::Name(Text("Нейтральное имя"), NG_NEUTER, false)
    };
    Check(personFormatter.FormatUtf8("@PER", neutralPerson, &output),
          "neuter TTK_PERSON uses the legacy no-suffix placeholder");
    Check(Bytes(output) == "Нейтральное имя", "neuter person placeholder resolves");
}

static void TestFailuresAreAtomic() {
    TextFormatter formatter;
    formatter.m_language = 25;
    StringTable table;
    formatter.m_stringTable = &table;

    NiTArray<String> goodList;
    goodList.Add(String("\xEE\xE4\xE8\xED")); // один, Windows-1251
    NiTArray<String> badList;
    badList.Add(String(std::string("a\0b", 3)));
    TextVariable number(TTK_NUMBER, "NUM");
    TextVariable string(TTK_STRING, "STR");
    TextVariable character(TTK_CHAR, "CHAR");
    TextVariable list(TTK_LIST, "LIST");
    list.values = &goodList;
    TextVariable bad(TTK_LIST, "BAD");
    bad.values = &badList;
    TextVariable person(TTK_PERSON, "PER");
    formatter.m_variables.Add(&number);
    formatter.m_variables.Add(&string);
    formatter.m_variables.Add(&character);
    formatter.m_variables.Add(&list);
    formatter.m_variables.Add(&bad);
    formatter.m_variables.Add(&person);

    Utf8Text output;
    KeepSentinel(output);
    const std::vector<Utf8FormatArgument> numeric = {Utf8FormatArgument::Number(7)};
    const std::vector<Utf8FormatArgument> stringArg = {Utf8FormatArgument::String(Text("строка"))};
    const std::vector<Utf8FormatArgument> charArg = {Utf8FormatArgument::Character(0x1F680)};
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
    Check(!Utf8Text::TryCreate(cp1251, invalidText), "CP1251 byte sequences are not accepted as UTF-8 values");
    Check(IsSentinel(output), "failed explicit UTF-8 construction does not affect formatter output");

    Check(!formatter.FormatUtf8("@CHAR", {Utf8FormatArgument::Character(0xD800)}, &output),
          "surrogate character argument is rejected");
    Check(IsSentinel(output), "invalid character leaves output unchanged");
    Check(!formatter.FormatUtf8("@CHAR", {Utf8FormatArgument::Character(0x110000)}, &output),
          "out-of-range Unicode scalar is rejected");
    Check(!formatter.FormatUtf8("@CHAR", {Utf8FormatArgument::Character(0)}, &output),
          "NUL character argument is rejected");
    Check(IsSentinel(output), "invalid scalar values leave output unchanged");

    Check(!formatter.FormatUtf8("@LIST", {Utf8FormatArgument::ListIndex(1)}, &output),
          "out-of-range list index is rejected");
    Check(!formatter.FormatUtf8("@BAD", {Utf8FormatArgument::ListIndex(0)}, &output),
          "list values with embedded NUL are rejected");
    Check(IsSentinel(output), "invalid list selections leave output unchanged");
    Check(!formatter.FormatUtf8("@PER", badGender, &output), "invalid name gender metadata is rejected");
    Check(IsSentinel(output), "invalid name metadata leaves output unchanged");
    Check(!formatter.FormatUtf8("@NUM", numeric, nullptr), "null output is rejected");

    // The source expands to @__NUM0. A translated placeholder not generated by this call is invalid.
    Put(table, "@__NUM0", "wrong @__NUM9");
    Check(!formatter.FormatUtf8("@NUM", numeric, &output), "out-of-range translated placeholder is rejected");
    Check(IsSentinel(output), "invalid translated placeholder leaves output unchanged");
    Put(table, "@__NUM0", "unfinished @");
    Check(!formatter.FormatUtf8("@NUM", numeric, &output), "malformed translated placeholder is rejected");
    Check(IsSentinel(output), "malformed translated placeholder leaves output unchanged");
    Put(table, "@__NUM0", "wrong @__STR0");
    Check(!formatter.FormatUtf8("@NUM", numeric, &output), "placeholder kind mismatch is rejected");
    Check(IsSentinel(output), "placeholder kind mismatch leaves output unchanged");
}

int main() {
    TestEveryTokenKindAndReordering();
    TestMissingEmptyAndSpecialCases();
    TestFailuresAreAtomic();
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
        formatter_marker = (
            "bool TextFormatter::FormatUtf8(\n"
            "    std::string_view source,\n"
            "    const std::vector<Utf8FormatArgument>& arguments,\n"
            "    Utf8Text* output) const {"
        )
        formatter = extract_cpp_definition(formatter_source, formatter_marker)

        table_source = (ROOT / "src/core/StringTable.cpp").read_text(encoding="utf-8")
        lookup_marker = "bool StringTable::LookupUtf8(unsigned int keyHash, Utf8Text* out) {"
        lookup = extract_cpp_definition(table_source, lookup_marker)

        cls.temp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.temp.cleanup)
        directory = Path(cls.temp.name)
        driver = HARNESS.replace("__PRODUCTION_FUNCTION__", formatter).replace(
            "__STRINGTABLE_LOOKUP__", lookup
        )
        (directory / "harness.cpp").write_text(driver, encoding="utf-8")
        cls.executable = directory / "textformatter-utf8-tokens"
        build = subprocess.run(
            [
                compiler, "-std=c++17", "-DPIRATES_LEGACY_CODEPAGE=1251", "-O1", "-w",
                "-I", str(ROOT / "src"),
                str(directory / "harness.cpp"),
                str(ROOT / "src/core/Utf8.cpp"),
                str(ROOT / "src/core/Utf8Text.cpp"),
                "-o", str(cls.executable),
            ],
            capture_output=True,
            text=True,
            timeout=180,
        )
        if build.returncode != 0:
            raise AssertionError("failed to compile production UTF-8 token formatter:\n" + build.stderr)

    def test_production_typed_utf8_token_formatter(self):
        result = subprocess.run(
            [str(self.executable)],
            capture_output=True,
            text=True,
            timeout=60,
        )
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn("ok: all fourteen token kinds format in English", result.stdout)
        self.assertIn("ok: translation can reorder and repeat generated placeholders", result.stdout)
        self.assertIn("ok: malformed translated placeholder is rejected", result.stdout)


if __name__ == "__main__":
    unittest.main()
