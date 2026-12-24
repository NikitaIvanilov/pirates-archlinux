#!/usr/bin/env python3
"""Production-linked tests for the lossless NameRecord UTF-8 formatter bridge."""

from __future__ import annotations

import os
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]

# The platform/container shims below are intentionally narrow: production
# GameTypes.h is included, but the test does not link the full Windows-era
# String implementation or Win32 SDK. The String shim models the public
# m_chars/Length surface and traps Length() on a null m_chars pointer, matching
# the production method's requirement that its character pointer be valid.
STUBS = {
    "windows.h": r"""
#pragma once
#ifndef __forceinline
#define __forceinline inline
#endif
""",
    "NiTArray.h": r"""
#pragma once
#include <vector>

template <class T>
class NiTArray {
public:
    unsigned int GetSize() const {
        return static_cast<unsigned int>(m_values.size());
    }

    const T& GetAt(unsigned int index) const {
        return m_values.at(index);
    }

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

#include <cstdlib>
#include <string>
#include <utility>

class String {
public:
    String() : m_storage(), m_chars(m_storage.c_str()) {}
    explicit String(const char* value)
        : m_storage(value == nullptr ? "" : value), m_chars(m_storage.c_str()) {}
    explicit String(const std::string& value)
        : m_storage(value), m_chars(m_storage.c_str()) {}

    String(const String& other)
        : m_storage(other.m_storage), m_chars(m_storage.c_str()) {}
    String(String&& other) noexcept
        : m_storage(std::move(other.m_storage)), m_chars(m_storage.c_str()) {
        other.Refresh();
    }

    String& operator=(const String& other) {
        if (this != &other) {
            m_storage = other.m_storage;
            Refresh();
        }
        return *this;
    }

    String& operator=(String&& other) noexcept {
        if (this != &other) {
            m_storage = std::move(other.m_storage);
            Refresh();
            other.Refresh();
        }
        return *this;
    }

    int Length() const {
        // Production BasicString::Length() dereferences the header preceding
        // m_chars. Trap here so a null pointer passed to Length() fails the test
        // deterministically instead of being hidden by the shim's own storage.
        if (m_chars == nullptr) {
            std::abort();
        }
        return static_cast<int>(m_storage.size());
    }

    std::string m_storage;
    const char* m_chars;

private:
    void Refresh() noexcept {
        m_chars = m_storage.c_str();
    }
};
""",
}

HARNESS = r"""
#include "core/Cp1251.h"
#include "core/Cp1252.h"
#include "core/Utf8FormatName.h"
#include "core/Utf8Text.h"
#include "game/GameTypes.h"

#include <cstdint>
#include <initializer_list>
#include <iostream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

class StringTable {
public:
    std::unordered_map<unsigned int, std::string> translations;
    unsigned int lastLookupHash = 0;
    unsigned int lookupCalls = 0;

    bool LookupUtf8(unsigned int keyHash, Utf8Text* output) {
        ++lookupCalls;
        lastLookupHash = keyHash;
        const auto found = translations.find(keyHash);
        if (found == translations.end()) {
            return false;
        }
        Utf8Text replacement;
        if (!Utf8Text::TryCreate(found->second, replacement)) {
            return false;
        }
        *output = std::move(replacement);
        return true;
    }
};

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

__PRODUCTION_FUNCTION__

static int failures = 0;

static void Check(bool condition, const char* message) {
    std::cout << (condition ? "ok: " : "FAIL: ") << message << '\n';
    if (!condition) {
        ++failures;
    }
}

static std::string RawBytes(std::initializer_list<unsigned int> bytes) {
    std::string result;
    result.reserve(bytes.size());
    for (unsigned int byte : bytes) {
        result.push_back(static_cast<char>(static_cast<unsigned char>(byte)));
    }
    return result;
}

static NameRecord MakeRecord(const std::string& bytes, int gender, int plural) {
    NameRecord record{};
    record.gender = gender;
    record.plural = plural;
    record.text = String(bytes);
    return record;
}

static unsigned int Hash(std::string_view bytes) {
    unsigned int hash = 0;
    for (unsigned char byte : bytes) {
        hash = hash * 33u + byte;
    }
    return hash;
}

static bool FormatRecord(
    TextFormatter& formatter,
    const NameRecord& record,
    Utf8Text& output) {
    const auto argument = Utf8FormatName::TryCreate(record);
    if (!argument) {
        return false;
    }
    return formatter.FormatUtf8("@NAME", {*argument}, &output);
}

static void TestLosslessConfiguredCodePage() {
    TextFormatter formatter;
    TextVariable nameToken;
    nameToken.kind = TTK_GENERIC;
    nameToken.name = String("NAME");
    formatter.m_variables.Add(&nameToken);

    Utf8Text output;
#if PIRATES_LEGACY_CODEPAGE == 1251
    const NameRecord cyrillic = MakeRecord(
        RawBytes({0xA8, 0xE6, ',', ' ', 0xB8, 0xEB, 0xEA, 0xE0,
                  ' ', 0x97, ' ', 0xAB, 0xC5, 0xB8, 0xBB, 0x96}),
        NG_FEMALE, 0);
    Check(FormatRecord(formatter, cyrillic, output),
          "CP1251 Russian NameRecord formats");
    Check(output.Bytes() == "Ёж, ёлка — «Её»–",
          "CP1251 preserves Ё/ё, en/em dashes and guillemets exactly");
#elif PIRATES_LEGACY_CODEPAGE == 1252
    const NameRecord western = MakeRecord(
        RawBytes({'C', 'a', 'f', 0xE9, ' ', 'd', 0xE9, 'j', 0xE0, ' ',
                  'v', 'u', ' ', 0x96, ' ', 0x93, 0x80, '2', '0', 0x94,
                  ' ', 0x97, ' ', 'l', '\'', 0xE9, 't', 0xE9}),
        NG_FEMALE, 0);
    Check(FormatRecord(formatter, western, output),
          "CP1252 Western European NameRecord formats");
    Check(output.Bytes() == "Café déjà vu – “€20” — l'été",
          "CP1252 preserves accents, euro, curly quotes and en/em dashes exactly");
#else
#error Unsupported test code page
#endif
    Check(Utf8Text::IsValid(output.Bytes()),
          "formatted bridge output is valid UTF-8");

    const NameRecord ascii = MakeRecord("Blackbeard", NG_MALE, 0);
    Check(FormatRecord(formatter, ascii, output) && output.Bytes() == "Blackbeard",
          "ordinary ASCII names are unchanged");

    const NameRecord empty = MakeRecord("", NG_NEUTER, 0);
    Check(FormatRecord(formatter, empty, output) && output.Empty(),
          "empty names are accepted without manufacturing text");
}

static void TestGenderAndPluralReachTypedFormatter() {
    const NameRecord male = MakeRecord("One", NG_MALE, 0);
    const NameRecord femalePlural = MakeRecord("Many", NG_FEMALE, 1);
    const NameRecord neuter = MakeRecord("Thing", NG_NEUTER, 0);

    const auto maleArgument = Utf8FormatName::TryCreate(male);
    const auto femaleArgument = Utf8FormatName::TryCreate(femalePlural);
    const auto neuterArgument = Utf8FormatName::TryCreate(neuter);
    Check(maleArgument.has_value() && femaleArgument.has_value() && neuterArgument.has_value(),
          "valid gender/plural NameRecords produce typed arguments");
    if (!maleArgument || !femaleArgument || !neuterArgument) {
        return;
    }

    TextFormatter formatter;
    formatter.m_language = LANGUAGE_FRENCH;
    TextVariable nameToken;
    nameToken.kind = TTK_GENERIC;
    nameToken.name = String("NAME");
    formatter.m_variables.Add(&nameToken);

    const std::string sourceKey =
        "@NAME__MALE0|@NAME__FEMALE_PLURAL1|@NAME__NEUTER2";
    StringTable table;
    table.translations.emplace(
        Hash(sourceKey),
        "@NAME__NEUTER2|@NAME__FEMALE_PLURAL1|@NAME__MALE0");
    formatter.m_stringTable = &table;

    Utf8Text output;
    const std::vector<Utf8FormatArgument> arguments = {
        *maleArgument, *femaleArgument, *neuterArgument
    };
    Check(formatter.FormatUtf8("@NAME|@NAME|@NAME", arguments, &output),
          "typed name arguments pass through production FormatUtf8");
    Check(table.lookupCalls == 1 && table.lastLookupHash == Hash(sourceKey),
          "FormatUtf8 builds the expected gender and plural token suffixes");
    Check(output.Bytes() == "Thing|Many|One",
          "translated name placeholders resolve to their original UTF-8 values");
}

static void TestInvalidInputIsRejectedAtomically() {
    TextFormatter formatter;
    TextVariable nameToken;
    nameToken.kind = TTK_GENERIC;
    nameToken.name = String("NAME");
    formatter.m_variables.Add(&nameToken);

    Utf8Text output;
    Check(Utf8Text::TryCreate("sentinel", output), "test sentinel is valid");
    const auto rejectsWithoutChangingOutput = [&](const NameRecord& record, const char* label) {
        const std::string before(output.Bytes());
        const bool formatted = FormatRecord(formatter, record, output);
        Check(!formatted, label);
        Check(output.Bytes() == before, "rejected NameRecord does not publish partial output");
    };

#if PIRATES_LEGACY_CODEPAGE == 1251
    rejectsWithoutChangingOutput(
        MakeRecord(RawBytes({0x98}), NG_MALE, 0),
        "undefined CP1251 byte 0x98 is rejected");
#elif PIRATES_LEGACY_CODEPAGE == 1252
    for (unsigned int byte : {0x81u, 0x8Du, 0x8Fu, 0x90u, 0x9Du}) {
        rejectsWithoutChangingOutput(
            MakeRecord(RawBytes({byte}), NG_MALE, 0),
            "undefined CP1252 byte is rejected");
    }
#endif

    rejectsWithoutChangingOutput(
        MakeRecord(RawBytes({'A', 0, 'B'}), NG_MALE, 0),
        "embedded NUL is rejected");
    NameRecord emptyWithoutBuffer = MakeRecord("", NG_MALE, 0);
    emptyWithoutBuffer.text.m_chars = nullptr;
    rejectsWithoutChangingOutput(
        emptyWithoutBuffer,
        "an empty String with a null character pointer is rejected before Length() is read");

    NameRecord missingString = MakeRecord("unreachable", NG_MALE, 0);
    missingString.text.m_chars = nullptr;
    rejectsWithoutChangingOutput(
        missingString,
        "a non-empty String with a null character pointer is rejected before Length() is read");

    rejectsWithoutChangingOutput(
        MakeRecord("Bad gender", 99, 0),
        "gender outside the NameRecord contract is rejected");
    rejectsWithoutChangingOutput(
        MakeRecord("Negative gender", -1, 0),
        "negative gender is rejected");
    rejectsWithoutChangingOutput(
        MakeRecord("Bad plural", NG_MALE, 2),
        "plural outside the NameRecord contract is rejected");
    rejectsWithoutChangingOutput(
        MakeRecord("Negative plural", NG_MALE, -1),
        "negative plural is rejected");
}

int main() {
    TestLosslessConfiguredCodePage();
    TestGenderAndPluralReachTypedFormatter();
    TestInvalidInputIsRejectedAtomically();
    return failures == 0 ? 0 : 1;
}
"""


def extract_cpp_definition(source: str, marker: str) -> str:
    """Extract the exact function body, including ordinary and C++ raw literals.

    This is not a substitute for linking the entire TextFormat.cpp translation
    unit. The marker assertions in setUpClass deliberately make a future move
    of name/token logic into helpers fail loudly until this harness links those
    production helpers instead of accidentally testing a thin wrapper.
    """
    start = source.find(marker)
    if start < 0:
        raise AssertionError(f"production definition not found: {marker}")
    opening = source.find("{", start)
    if opening < 0:
        raise AssertionError(f"opening brace not found: {marker}")

    depth = 0
    state = "code"
    escaped = False
    raw_terminator = None
    index = opening
    while index < len(source):
        char = source[index]
        following = source[index + 1] if index + 1 < len(source) else ""
        if state == "raw_string":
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
                delimiter_end = source.find("(", index + 2)
                if delimiter_end < 0:
                    raise AssertionError("unterminated C++ raw string delimiter")
                delimiter = source[index + 2:delimiter_end]
                if len(delimiter) > 16 or any(
                    char.isspace() or char in "()\\" for char in delimiter
                ):
                    raise AssertionError("invalid C++ raw string delimiter")
                raw_terminator = ")" + delimiter + '"'
                state = "raw_string"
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
    raise AssertionError(f"closing brace not found: {marker}")


class Utf8FormatNameBridgeTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        compiler = os.environ.get("CXX") or next(
            (
                shutil.which(name)
                for name in ("c++", "g++", "clang++")
                if shutil.which(name)
            ),
            None,
        )
        if compiler is None:
            raise unittest.SkipTest("a C++ compiler is required for bridge regression tests")

        formatter_source = (ROOT / "src/core/TextFormat.cpp").read_text(encoding="utf-8")
        formatter = extract_cpp_definition(
            formatter_source, "bool TextFormatter::FormatUtf8("
        )
        for required in (
            "Utf8FormatArgument::UFA_NAME",
            "arg.m_gender",
            "arg.m_plural",
            "m_stringTable->LookupUtf8",
            "genderSuffixes",
            "Utf8Text::TryCreate",
        ):
            if required not in formatter:
                raise AssertionError(
                    "TextFormatter::FormatUtf8 no longer contains the production "
                    f"behavior exercised by this extracted-body harness: {required}. "
                    "Update the harness to link any newly extracted production helpers."
                )

        # Guard the String shim against silent drift from the real field/method names.
        # This verifies the interface shape, not the owning-string implementation semantics.
        string_header = (ROOT / "src/core/String.h").read_text(encoding="utf-8")
        for required in ("T* m_chars;", "int Length() const"):
            if required not in string_header:
                raise AssertionError(
                    f"production String interface changed; update the test shim: {required}"
                )

        cls.temp = tempfile.TemporaryDirectory(prefix="utf8-name-record-bridge-")
        cls.addClassCleanup(cls.temp.cleanup)
        directory = Path(cls.temp.name)
        stub_root = directory / "stubs"
        for relative, contents in STUBS.items():
            path = stub_root / relative
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(contents, encoding="utf-8")

        driver = HARNESS.replace("__PRODUCTION_FUNCTION__", formatter)
        driver_path = directory / "driver.cpp"
        driver_path.write_text(driver, encoding="utf-8")

        cls.executables = {}
        for codepage in (1251, 1252):
            executable = directory / f"name-record-bridge-{codepage}"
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
                "-D__cdecl=",
                f"-DPIRATES_LEGACY_CODEPAGE={codepage}",
                "-I",
                str(stub_root),
                "-I",
                str(ROOT / "src"),
                str(driver_path),
                str(ROOT / "src/core/Utf8.cpp"),
                str(ROOT / "src/core/Utf8Text.cpp"),
                str(ROOT / "src/core/Utf8FormatName.cpp"),
                "-o",
                str(executable),
            ]
            build = subprocess.run(
                command,
                capture_output=True,
                text=True,
                timeout=180,
            )
            if build.returncode != 0:
                raise AssertionError(
                    f"failed to compile the production NameRecord bridge for CP{codepage}:\n"
                    + build.stderr
                )
            cls.executables[codepage] = executable

    def test_lossless_name_record_bridge_cp1251(self):
        result = subprocess.run(
            [str(self.executables[1251])],
            capture_output=True,
            text=True,
            timeout=60,
        )
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn("CP1251 preserves Ё/ё", result.stdout)

    def test_lossless_name_record_bridge_cp1252(self):
        result = subprocess.run(
            [str(self.executables[1252])],
            capture_output=True,
            text=True,
            timeout=60,
        )
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn("CP1252 preserves accents", result.stdout)


if __name__ == "__main__":
    unittest.main()
