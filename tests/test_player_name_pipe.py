#!/usr/bin/env python3
"""Production-linked regression tests for the Modern player-name pipe delimiter."""

from __future__ import annotations

import re
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]

DRIVER = r"""
#include "core/Utf8NamesCodec.h"
#include "game/P64XSaveExtension.h"
#include "game/Utf8NamesStore.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

static void Require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

class MemoryStream final : public P64XSaveExtension::Stream {
public:
    std::size_t Read(void* destination, std::size_t size) override {
        const std::size_t available = bytes.size() - position;
        const std::size_t count = std::min(size, available);
        if (count != 0) {
            std::memcpy(destination, bytes.data() + position, count);
            position += count;
        }
        return count;
    }

    std::size_t Write(const void* source, std::size_t size) override {
        if (size != 0) {
            const auto* begin = static_cast<const std::uint8_t*>(source);
            bytes.insert(bytes.end(), begin, begin + size);
            position += size;
        }
        return size;
    }

    std::uint64_t Position() override { return position; }
    std::uint64_t Length() override { return bytes.size(); }

    std::vector<std::uint8_t> bytes;
    std::size_t position = 0;
};

static void SkipLegacyChunk(std::uint32_t, P64XSaveExtension::ChunkInput& chunk, void*) {
    Require(chunk.SkipRemaining(), "could not skip legacy chunk");
}

int main() {
    // Keyboard characters and committed IME scalars enter the same code-point gate.
    Require(!Utf8PlayerNameRules::IsAllowedInputCodePoint(U'|'), "pipe was allowed as a typed scalar");
    Require(Utf8PlayerNameRules::IsAllowedInputCodePoint(U'A'), "ASCII letter was rejected");
    Require(Utf8PlayerNameRules::IsAllowedInputCodePoint(U'Ж'), "Cyrillic text was rejected");
    Require(Utf8PlayerNameRules::IsAllowedInputCodePoint(U'é'), "accented text was rejected");
    Require(Utf8PlayerNameRules::IsAllowedInputCodePoint(0x1F9ED), "other Unicode scalar was rejected");

    // Clipboard paste removes only U+007C and preserves the exact UTF-8 bytes around it.
    std::string filtered = "unchanged";
    Require(Utf8PlayerNameRules::FilterPasteText("É|船", filtered), "valid clipboard text was rejected");
    Require(filtered == "É船", "clipboard filtering changed text other than U+007C");
    filtered = "sentinel";
    const std::string malformed(1, static_cast<char>(0xC0));
    Require(!Utf8PlayerNameRules::FilterPasteText(malformed, filtered), "malformed clipboard UTF-8 was accepted");
    Require(filtered == "sentinel", "failed clipboard filtering modified its output");

    // The exact production gate used by StoreUtf8PlayerName must not invoke its Set callback for a pipe.
    int setterCalls = 0;
    Require(!Utf8PlayerNameRules::StoreIfValid("Jean|Paul", [&]() {
        ++setterCalls;
        return true;
    }), "invalid player name passed the store gate");
    Require(setterCalls == 0, "SetUtf8PlayerName callback was reached for an invalid name");

    // A name without the delimiter is stored and survives the production P64X writer/reader unchanged.
    Utf8NamesStore store;
    Utf8NamesCodec::Names initial;
    Require(store.Replace(initial), "could not initialize UTF-8 store");
    const std::string safeName = "Jean Élodie";
    int validSetterCalls = 0;
    Require(Utf8PlayerNameRules::StoreIfValid(safeName, [&]() {
        ++validSetterCalls;
        Utf8NamesCodec::Names updated = store.Get();
        updated.playerName = safeName;
        return store.Replace(updated);
    }), "valid player name was refused");
    Require(validSetterCalls == 1, "valid player name did not reach the store exactly once");
    Require(store.Get().playerName == safeName, "valid name changed in the UTF-8 store");

    MemoryStream stream;
    const std::array<std::uint8_t, 4> population = {1, 2, 3, 4};
    const std::array<std::uint8_t, 8> ironManName{};
    const std::array<std::uint8_t, 7> ironManFight{};
    Require(P64XSaveExtension::Write(
        stream, population.data(), population.size(), false,
        ironManName.data(), ironManName.size(),
        ironManFight.data(), ironManFight.size(), &store.Get()),
        "P64X save failed for a valid player name");

    stream.position = 0;
    Utf8NamesCodec::Names loaded;
    bool hasUtf8Names = false;
    const auto readResult = P64XSaveExtension::Read(
        stream, SkipLegacyChunk, nullptr, loaded, hasUtf8Names);
    Require(readResult == P64XSaveExtension::ReadResult::Complete, "P64X load failed");
    Require(hasUtf8Names, "P64X tag 4 was not restored");
    Require(loaded.playerName == safeName, "save/load changed a player name without a pipe");

    std::cout << "ok\\n";
    return 0;
}
"""


class PlayerNamePipeTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        compiler = next(
            (shutil.which(name) for name in ("c++", "g++", "clang++") if shutil.which(name)),
            None,
        )
        if compiler is None:
            raise unittest.SkipTest("no C++ compiler available")

        cls.temp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.temp.cleanup)
        directory = Path(cls.temp.name)
        driver = directory / "driver.cpp"
        executable = directory / "player-name-pipe"
        driver.write_text(DRIVER, encoding="utf-8")

        sources = [
            ROOT / "src/core/Utf8.cpp",
            ROOT / "src/core/Cp1251.cpp",
            ROOT / "src/core/Utf8NamesCodec.cpp",
            ROOT / "src/game/Utf8NamesStore.cpp",
            ROOT / "src/game/P64XSaveExtension.cpp",
            driver,
        ]
        result = subprocess.run(
            [
                compiler, "-std=c++23", "-Wall", "-Wextra", "-Werror", "-pedantic",
                "-I", str(ROOT / "src"),
                *map(str, sources),
                "-o", str(executable),
            ],
            capture_output=True,
            text=True,
            timeout=180,
        )
        if result.returncode != 0:
            raise AssertionError("failed to compile production player-name/P64X sources:\\n" + result.stderr)
        cls.executable = executable

    def test_production_filter_store_gate_and_p64x_round_trip(self):
        result = subprocess.run(
            [str(self.executable)], capture_output=True, text=True, timeout=60
        )
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.stdout.strip(), "ok")

    def test_editor_routes_player_and_ship_names_through_separate_policies(self):
        source = (ROOT / "src/menu/NewGame.cpp").read_text(encoding="utf-8")
        self.assertRegex(
            source,
            r"HandleNameEditorKey\\(name, key, g_fonts\\[s_signupNameFont\\], g_hudWidth / 4, true\\)",
        )
        self.assertEqual(
            len(re.findall(r"HandleNameEditorKey\\(name, key, NULL, g_hudWidth / 4, false\\)", source)),
            2,
        )
        self.assertIn(
            "InsertNameCodePoint(name, TextInputCodePoint(key), font, maximumWidth, playerName)",
            source,
        )
        self.assertIn(
            "InsertNameText(name, clipboard, font, maximumWidth, playerName)",
            source,
        )
        self.assertIn(
            "Utf8PlayerNameRules::StoreIfValid(utf8, [&]()",
            source,
        )
        self.assertIn("SetUtf8PlayerName(utf8, legacy)", source)

    def test_sdl_committed_text_including_ime_uses_the_same_codepoint_route(self):
        source = (ROOT / "src/platform/SdlHost.cpp").read_text(encoding="utf-8")
        self.assertIn("case SDL_EVENT_TEXT_INPUT:", source)
        self.assertIn(
            "Post(WM_CHAR, static_cast<WPARAM>(codePoint), SDL_TEXT_INPUT_LPARAM);",
            source,
        )


if __name__ == "__main__":
    unittest.main()
