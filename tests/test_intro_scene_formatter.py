"""Production-linked tests for the six IntroScene UTF-8 caption operations.

The test compiles the production TextFormatter::FormatUtf8Literal,
TextFormatter::FormatUtf8, StringTable::LookupUtf8 and Utf8FormatName bridge
implementations. It calls the exact IntroSceneText helpers used by
IntroScene.cpp and reads expected translations and NATIONALITY values from the
real Russian localization files. Only String/engine-container edges are stubbed.
"""

from __future__ import annotations

import csv
import re
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
TEXT_FORMAT = ROOT / "src/core/TextFormat.cpp"
STRING_TABLE = ROOT / "src/core/StringTable.cpp"
TEXT_INI = ROOT / "localization/ru/text.ini"
STRINGS_TSV = ROOT / "localization/ru/strings.tsv"

CAPTION_HASHES = (
    "20D33057",  # I1
    "EA251A29",  # I2
    "2E772699",  # I3
    "CFFED663",  # I4
    "0DEC9E29",  # I5 Dutch
    "37D91372",  # I5 French
    "84E3B4FD",  # I5 English
    "CE9B32A6",  # I5 Spanish
    "41377087",  # I6
)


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
    raw_terminator = ""
    index = opening
    while index < len(source):
        char = source[index]
        following = source[index + 1] if index + 1 < len(source) else ""

        if state == "raw":
            if source.startswith(raw_terminator, index):
                state = "code"
                index += len(raw_terminator) - 1
        elif state == "line_comment":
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
            elif char == "R" and following == '"':
                delimiter_start = index + 2
                delimiter_end = source.find("(", delimiter_start)
                if delimiter_end < 0:
                    raise AssertionError("malformed raw string delimiter")
                delimiter = source[delimiter_start:delimiter_end]
                raw_terminator = ")" + delimiter + '"'
                state = "raw"
                index = delimiter_end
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

    raise AssertionError(f"closing brace not found for {marker}")


def load_russian_translations() -> dict[str, str]:
    with STRINGS_TSV.open("r", encoding="utf-8-sig", newline="") as stream:
        rows = csv.DictReader(stream, delimiter="\t", quotechar='"')
        found = {
            row["hash"].upper(): row["translation"]
            for row in rows
            if row.get("hash") and row["hash"].upper() in CAPTION_HASHES
        }
    missing = set(CAPTION_HASHES) - set(found)
    if missing:
        raise AssertionError(f"Russian strings.tsv is missing caption rows: {sorted(missing)}")
    return found


def load_nationality_values(codepage: int) -> list[str]:
    if codepage == 1252:
        # Western-codepage build fixture: the real Russian text.ini is CP1251,
        # so use the same four list positions with representable source values.
        return ["Spanish", "English", "French", "Dutch"]
    raw = TEXT_INI.read_bytes().decode("cp1251")
    match = re.search(r"(?ms)^\[NATIONALITY\]\s*(.*?)(?=^\[|\Z)", raw)
    if not match:
        raise AssertionError("text.ini has no NATIONALITY token section")
    token_body = match.group(1)
    type_match = re.search(r"(?mi)^\s*Type\s*=\s*(\S+)\s*$", token_body)
    if not type_match or type_match.group(1) != "__VAR":
        raise AssertionError("NATIONALITY must remain a __VAR token")
    values = re.findall(r"(?mi)^\s*Value\s*=\s*(.*?)\s*$", token_body)
    if len(values) < 4:
        raise AssertionError("NATIONALITY must contain the four intro nation entries")
    return values


def cpp_bytes(value: str, encoding: str = "utf-8") -> str:
    return '"' + "".join(f"\\x{byte:02X}" for byte in value.encode(encoding)) + '"'


def hash33(value: str, encoding: str = "cp1251") -> int:
    result = 0
    for byte in value.encode(encoding):
        result = (result * 33 + byte) & 0xFFFFFFFF
    return result


HARNESS_TEMPLATE = r"""
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "core/TextFormat.h"
#include "core/Cp1251.h"
#include "core/Cp1252.h"

class StringTable {
public:
    bool m_isUtf8Catalogue = true;
    std::unordered_map<unsigned int, std::string> m_utf8Translations;

    bool LookupUtf8(unsigned int keyHash, Utf8Text* output);
    bool IsUtf8Catalogue() const { return m_isUtf8Catalogue; }
};

__STRINGTABLE_LOOKUP__

#include "menu/IntroSceneText.h"

static int g_legacyCalls = 0;

TextFormatter::TextFormatter()
    : m_language(LANGUAGE_ENGLISH_US),
      m_stringTable(nullptr),
      m_outputSize(0),
      m_output(nullptr),
      m_tokenPrefix('@') {
}
TextFormatter::~TextFormatter() = default;
String TextFormatter::GetLanguageCode() { return String(); }
void TextFormatter::GetStringTableName(int, String*) {}
void TextFormatter::SelectDefaultLanguage(bool) {}

char* TextFormatter::SetTextArgs(const char* format, ...) {
    ++g_legacyCalls;
    if (m_output != nullptr && m_outputSize > 0) {
        std::snprintf(m_output, static_cast<std::size_t>(m_outputSize),
                      "LEGACY:%s", format == nullptr ? "" : format);
    }
    return m_output;
}

__FORMAT_UTF8_LITERAL__
__FORMAT_UTF8_TOKENS__

static int g_failures = 0;
static void Check(bool condition, const char* message) {
    std::printf("%s: %s\n", condition ? "ok" : "FAIL", message);
    if (!condition) ++g_failures;
}

static std::string BufferBytes(const char* value) {
    return std::string(value);
}

static void AddCatalogueRows(StringTable& table) {
__CATALOGUE_ROWS__
}

class RecordingFormatter : public TextFormatter {
public:
    int hookCalls = 0;
    std::string hookSuffix;

    void OnTextFormatted(String* text) override {
        ++hookCalls;
        if (!hookSuffix.empty() && text != nullptr) {
            text->storage += hookSuffix;
            text->m_chars = text->storage.c_str();
        }
    }
};

static void AddTokens(
    RecordingFormatter& formatter,
    NiTArray<String>& nationalityValues,
    TextVariable& nationality,
    TextVariable& pcName,
    TextVariable& genericName)
{
    for (const char* value : __NATIONALITY_VALUES__) {
        nationalityValues.Add(String(value));
    }

    nationality.kind = TTK_LIST;
    nationality.name = String("NATIONALITY");
    nationality.values = &nationalityValues;
    nationality.valuesAreUtf8 = false;

    pcName.kind = TTK_MALE;
    pcName.name = String("PCNAME");

    genericName.kind = TTK_GENERIC;
    genericName.name = String("GEN");

    formatter.m_variables.Add(&nationality);
    formatter.m_variables.Add(&pcName);
    formatter.m_variables.Add(&genericName);
}

static void Configure(
    RecordingFormatter& formatter,
    StringTable& table,
    char* output,
    std::size_t capacity)
{
    formatter.m_language = LANGUAGE_RUSSIAN;
    formatter.m_stringTable = &table;
    formatter.m_output = output;
    formatter.m_outputSize = static_cast<int>(capacity);
}

static void TestFourLiteralCaptions(
    RecordingFormatter& formatter,
    StringTable& table,
    char* buffer,
    std::size_t capacity)
{
    IntroSceneText::SetLiteralCaption(
        formatter, &table, true,
        "Seeking passage to the New\nWorld, you inquire at a public house.",
        buffer, capacity);
    Check(BufferBytes(buffer) == __I1_TRANSLATION__,
          "I1 resolves the real Russian translation with its embedded newline");
    Check(buffer[std::strlen(buffer)] == '\0', "I1 output is NUL terminated");

    IntroSceneText::SetLiteralCaption(
        formatter, &table, true,
        "If ye be lookin' for passage\nto the Americas, ye can sign up here.",
        buffer, capacity);
    Check(BufferBytes(buffer) == __I2_TRANSLATION__,
          "I2 resolves the real Russian translation and remains a literal caption");

    IntroSceneText::SetLiteralCaption(
        formatter, &table, true,
        "Ye need to sign on as part of a crew.  The\ncaptains at yonder tables will gladly take ye aboard.",
        buffer, capacity);
    Check(BufferBytes(buffer) == __I3_TRANSLATION__,
          "I3 preserves the original two spaces and embedded newline");

    IntroSceneText::SetLiteralCaption(
        formatter, &table, true,
        "There be French, Spanish, Dutch and English ships a'\n"
        "lookin' for able-bodied lads such as yerself.  Take yer pick!",
        buffer, capacity);
    Check(BufferBytes(buffer) == __I4_TRANSLATION__,
          "I4 preserves the original multiline phrase");

    Check(formatter.hookCalls == 4,
          "legacy OnTextFormatted hook runs for all four UTF-8 literals");
}

static void TestNationalities(
    RecordingFormatter& formatter,
    StringTable& table,
    char* buffer,
    std::size_t capacity)
{
    // Exact tableNations order from IntroScene.cpp; this covers list indices 0..3.
    const int introTableNations[] = {2, 0, 3, 1};
#if defined(PIRATES_LEGACY_CODEPAGE) && PIRATES_LEGACY_CODEPAGE == 1252
    formatter.m_language = LANGUAGE_ENGLISH_US;
    const std::string expected[] = {
        "Sign aboard with the French.",
        "Sign aboard with the Spanish.",
        "Sign aboard with the Dutch.",
        "Sign aboard with the English."
    };
#else
    const std::string expected[] = {
        __I5_FRENCH__, __I5_SPANISH__, __I5_DUTCH__, __I5_ENGLISH__
    };
#endif

    for (int i = 0; i < 4; ++i) {
        IntroSceneText::SetNationalityCaption(
            formatter, &table, true, introTableNations[i], buffer, capacity);
        Check(BufferBytes(buffer) == expected[i],
              "I5 @NATIONALITY uses the correct typed list index for each intro table nation");
    }
    formatter.m_language = LANGUAGE_RUSSIAN;
}

static void TestPlayerName(
    RecordingFormatter& formatter,
    StringTable& table,
    char* buffer,
    std::size_t capacity)
{
    NameRecord playerName{};
    playerName.gender = NG_MALE;
    playerName.plural = 0;
    playerName.text = String(__PLAYER_NAME_BYTES__);

    IntroSceneText::SetWelcomeCaption(
        formatter, &table, true, playerName, buffer, capacity);
    Check(BufferBytes(buffer) == __I6_TRANSLATION__,
          "I6 @PCNAME resolves the Russian translation with the UTF-8 player name");
    Check(formatter.hookCalls == 9,
          "legacy OnTextFormatted hook runs for all six migrated operation families");
}

static void TestPostFormatHookMutationAndCapacity(
    RecordingFormatter& formatter,
    StringTable& table,
    char* buffer,
    std::size_t capacity)
{
    const int oldHookCalls = formatter.hookCalls;
    formatter.m_language = LANGUAGE_ENGLISH_US;
    formatter.hookSuffix = "!";

    IntroSceneText::SetLiteralCaption(
        formatter, &table, true, "Ahoy", buffer, capacity);
    Check(BufferBytes(buffer) == "Ahoy!",
          "post-format hook mutations are published in the UTF-8 caption");

    char small[8] = "stale";
    formatter.m_output = small;
    formatter.m_outputSize = sizeof(small);
    formatter.hookSuffix = "12345678";
    IntroSceneText::SetLiteralCaption(
        formatter, &table, true, "Hi", small, sizeof(small));
    Check(small[0] == '\0',
          "post-format hook expansion beyond capacity leaves no partial or stale caption");

    formatter.hookSuffix.clear();
    formatter.m_output = buffer;
    formatter.m_outputSize = static_cast<int>(capacity);
    formatter.m_language = LANGUAGE_RUSSIAN;
    Check(formatter.hookCalls == oldHookCalls + 2,
          "post-format hook is invoked exactly once for each UTF-8 caption");
}

static void TestNameMetadata(RecordingFormatter& formatter, StringTable& table) {
    NameRecord name{};
    name.gender = NG_FEMALE;
    name.plural = 1;
    name.text = String(__METADATA_NAME_BYTES__);
    const auto argument = Utf8FormatName::TryCreate(name);
    Check(argument.has_value(), "NameRecord gender/plural metadata produces a typed name argument");
    if (!argument) return;

    table.m_utf8Translations.emplace(__METADATA_HASH__, "@GEN__FEMALE_PLURAL0");
    Utf8Text output;
    Check(formatter.FormatUtf8("@GEN", {*argument}, &output),
          "typed name metadata reaches the production token formatter");
    Check(BufferBytes(output.c_str()) == __METADATA_NAME_UTF8__,
          "the formatter retains female/plural metadata in the generated placeholder");
}

static void TestFailureAtomicityAndStaleCaption(
    RecordingFormatter& formatter,
    StringTable& table,
    char* buffer,
    std::size_t capacity)
{
    char small[8] = "stale";
    formatter.m_output = small;
    formatter.m_outputSize = sizeof(small);
    IntroSceneText::SetLiteralCaption(
        formatter, &table, true,
        "Seeking passage to the New\nWorld, you inquire at a public house.",
        small, sizeof(small));
    Check(small[0] == '\0',
          "capacity failure leaves no partially published caption and does not render stale text");

    formatter.m_output = buffer;
    formatter.m_outputSize = static_cast<int>(capacity);
    std::strcpy(buffer, "previous caption");
    IntroSceneText::SetLiteralCaption(
        formatter, &table, true, "Invalid @TOKEN literal", buffer, capacity);
    Check(BufferBytes(buffer) == "LEGACY:Invalid @TOKEN literal",
          "formatting failure replaces the previous caption with a legacy-formatted result");

    NameRecord invalid{};
    invalid.gender = 99;
    invalid.plural = 0;
    invalid.text = String("invalid");
    std::strcpy(buffer, "previous player caption");
    IntroSceneText::SetWelcomeCaption(
        formatter, &table, true, invalid, buffer, capacity);
    Check(BufferBytes(buffer) == "LEGACY:Welcome aboard Mr. @PCNAME.  We sail with the tide.",
          "failed Utf8FormatName conversion falls back to the legacy name formatter");
}

static void TestLegacyCatalogueFallback(
    RecordingFormatter& formatter,
    StringTable& table,
    char* buffer,
    std::size_t capacity)
{
    const int oldHooks = formatter.hookCalls;
    const int oldLegacyCalls = g_legacyCalls;
    formatter.m_language = LANGUAGE_FRENCH;
    table.m_isUtf8Catalogue = false;
    std::strcpy(buffer, "old");

    IntroSceneText::SetLiteralCaption(
        formatter, &table, false, "legacy caption", buffer, capacity);
    Check(g_legacyCalls == oldLegacyCalls + 1 &&
          BufferBytes(buffer) == "LEGACY:legacy caption",
          "non-UTF-8 STR locale selects the legacy SetText route");

    IntroSceneText::SetNationalityCaption(
        formatter, &table, false, 2, buffer, capacity);
    Check(g_legacyCalls == oldLegacyCalls + 2,
          "legacy NATIONALITY path remains selected for STR catalogues");

    NameRecord name{};
    name.gender = NG_MALE;
    name.plural = 0;
    name.text = String("Captain");
    IntroSceneText::SetWelcomeCaption(
        formatter, &table, false, name, buffer, capacity);
    Check(g_legacyCalls == oldLegacyCalls + 3,
          "legacy PCNAME path remains selected for STR catalogues");
    Check(formatter.hookCalls == oldHooks,
          "the UTF-8 hook adapter is not used on legacy catalogue paths");
}

int main() {
    StringTable table;
    RecordingFormatter formatter;
    char buffer[4096] = {};
    NiTArray<String> nationalityValues;
    TextVariable nationality;
    TextVariable pcName;
    TextVariable genericName;

    Configure(formatter, table, buffer, sizeof(buffer));
    AddTokens(formatter, nationalityValues, nationality, pcName, genericName);
    AddCatalogueRows(table);

    TestFourLiteralCaptions(formatter, table, buffer, sizeof(buffer));
    TestNationalities(formatter, table, buffer, sizeof(buffer));
    TestPlayerName(formatter, table, buffer, sizeof(buffer));
    TestPostFormatHookMutationAndCapacity(formatter, table, buffer, sizeof(buffer));
    TestNameMetadata(formatter, table);
    TestFailureAtomicityAndStaleCaption(formatter, table, buffer, sizeof(buffer));
    TestLegacyCatalogueFallback(formatter, table, buffer, sizeof(buffer));

    return g_failures == 0 ? 0 : 1;
}
"""


def test_main(codepage: int) -> int:
    translations = load_russian_translations()
    nationality_values = load_nationality_values(codepage)
    legacy_encoding = "cp1251" if codepage == 1251 else "cp1252"
    player_name = "Александр" if codepage == 1251 else "André"
    metadata_name = "Команда" if codepage == 1251 else "Équipe"
    ini_text = TEXT_INI.read_bytes().decode("cp1251")
    pc_section = re.search(r"(?ms)^\[PCNAME\]\s*(.*?)(?=^\[|\Z)", ini_text)
    assert pc_section and re.search(r"(?mi)^\s*Type\s*=\s*__MALE\s*$", pc_section.group(1))

    text_format_source = TEXT_FORMAT.read_text(encoding="utf-8")
    string_table_source = STRING_TABLE.read_text(encoding="utf-8")
    literal_impl = extract_cpp_definition(
        text_format_source, "bool TextFormatter::FormatUtf8Literal("
    )
    token_impl = extract_cpp_definition(
        text_format_source, "bool TextFormatter::FormatUtf8("
    )
    lookup_impl = extract_cpp_definition(
        string_table_source, "bool StringTable::LookupUtf8("
    )

    catalogue_entries = [
        f"    table.m_utf8Translations.emplace(0x{key}u, {cpp_bytes(translations[key])});"
        for key in CAPTION_HASHES
    ]
    values_cpp = "{ " + ", ".join(cpp_bytes(value, legacy_encoding) for value in nationality_values[:4]) + " }"
    metadata_hash = hash33("@GEN__FEMALE_PLURAL0")
    player_expected = translations["41377087"].replace("@PCNAME__MALE0", player_name)

    harness = HARNESS_TEMPLATE
    harness = harness.replace("__STRINGTABLE_LOOKUP__", lookup_impl)
    harness = harness.replace("__FORMAT_UTF8_LITERAL__", literal_impl)
    harness = harness.replace("__FORMAT_UTF8_TOKENS__", token_impl)
    harness = harness.replace("__CATALOGUE_ROWS__", "\n".join(catalogue_entries))
    harness = harness.replace("__NATIONALITY_VALUES__", values_cpp)
    harness = harness.replace("__I1_TRANSLATION__", cpp_bytes(translations["20D33057"]))
    harness = harness.replace("__I2_TRANSLATION__", cpp_bytes(translations["EA251A29"]))
    harness = harness.replace("__I3_TRANSLATION__", cpp_bytes(translations["2E772699"]))
    harness = harness.replace("__I4_TRANSLATION__", cpp_bytes(translations["CFFED663"]))
    harness = harness.replace("__I5_FRENCH__", cpp_bytes(translations["37D91372"]))
    harness = harness.replace("__I5_SPANISH__", cpp_bytes(translations["CE9B32A6"]))
    harness = harness.replace("__I5_DUTCH__", cpp_bytes(translations["0DEC9E29"]))
    harness = harness.replace("__I5_ENGLISH__", cpp_bytes(translations["84E3B4FD"]))
    harness = harness.replace("__I6_TRANSLATION__", cpp_bytes(player_expected))
    harness = harness.replace("__PLAYER_NAME_BYTES__", cpp_bytes(player_name, legacy_encoding))
    harness = harness.replace("__METADATA_NAME_BYTES__", cpp_bytes(metadata_name, legacy_encoding))
    harness = harness.replace("__METADATA_NAME_UTF8__", cpp_bytes(metadata_name))
    harness = harness.replace("__METADATA_HASH__", f"0x{metadata_hash:08X}u")

    compiler = next(
        (shutil.which(name) for name in ("c++", "g++", "clang++") if shutil.which(name)),
        None,
    )
    if compiler is None:
        raise unittest.SkipTest("a C++23 compiler is required")

    stubs = {
        "NiTArray.h": r"""
#pragma once
#include <vector>
template <class T>
class NiTArray {
public:
    unsigned int GetSize() const { return static_cast<unsigned int>(values.size()); }
    const T& GetAt(unsigned int index) const { return values.at(index); }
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
#include <utility>
class String {
public:
    String() : storage(), m_chars(storage.c_str()) {}
    String(const char* value) : storage(value == nullptr ? "" : value), m_chars(storage.c_str()) {}
    String(const std::string& value) : storage(value), m_chars(storage.c_str()) {}
    String(const String& other) : storage(other.storage), m_chars(storage.c_str()) {}
    String(String&& other) noexcept : storage(std::move(other.storage)), m_chars(storage.c_str()) {
        other.Refresh();
    }
    String& operator=(const String& other) {
        if (this != &other) { storage = other.storage; Refresh(); }
        return *this;
    }
    String& operator=(String&& other) noexcept {
        if (this != &other) { storage = std::move(other.storage); Refresh(); other.Refresh(); }
        return *this;
    }
    int Length() const { return static_cast<int>(storage.size()); }
    std::string storage;
    const char* m_chars;
private:
    void Refresh() { m_chars = storage.c_str(); }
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
""",
    }

    with tempfile.TemporaryDirectory(prefix="intro-scene-formatter-") as temp:
        directory = Path(temp)
        stub_root = directory / "stubs"
        for relative, content in stubs.items():
            path = stub_root / relative
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(content, encoding="utf-8")
        driver = directory / "intro_scene_formatter.cpp"
        executable = directory / "intro_scene_formatter"
        driver.write_text(harness, encoding="utf-8")

        command = [
            compiler,
            "-std=c++23",
            "-Wall",
            "-Wextra",
            "-Werror",
            "-Wno-unused-parameter",
            "-pedantic",
            "-DPIRATES_MODERN",
            "-DPIRATES_LINUX",
            f"-DPIRATES_LEGACY_CODEPAGE={codepage}",
            "-D__cdecl=",
            "-I",
            str(stub_root),
            "-I",
            str(ROOT / "src"),
            str(driver),
            str(ROOT / "src/core/Utf8.cpp"),
            str(ROOT / "src/core/Utf8Text.cpp"),
            str(ROOT / "src/core/Utf8FormatName.cpp"),
            "-o",
            str(executable),
        ]
        build = subprocess.run(command, capture_output=True, text=True, timeout=180)
        if build.returncode != 0:
            raise AssertionError("production formatter harness did not compile:\n" + build.stderr)

        run = subprocess.run([str(executable)], capture_output=True, text=True, timeout=60)
        if run.returncode != 0:
            raise AssertionError("production formatter harness failed:\n" + run.stdout + run.stderr)
        print(run.stdout)


class IntroSceneFormatterTests(unittest.TestCase):
    def test_six_intro_caption_paths_use_production_utf8_helpers_under_cp1251(self):
        test_main(1251)

    def test_player_name_bridge_and_consumer_helpers_under_cp1252(self):
        test_main(1252)


if __name__ == "__main__":
    unittest.main()
