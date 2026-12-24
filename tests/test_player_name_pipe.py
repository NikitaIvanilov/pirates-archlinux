#!/usr/bin/env python3
"""Production-linked regression tests for the Modern player-name pipe delimiter."""

from __future__ import annotations

import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]

DRIVER = r"""
#include "core/Utf8.h"
#include "core/Utf8NamesCodec.h"
#include "core/Utf8Text.h"
#include "game/P64XSaveExtension.h"
#include "game/Utf8NameLegacyProjection.h"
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

static MemoryStream WriteNames(const Utf8NamesCodec::Names& names) {
    MemoryStream stream;
    const std::array<std::uint8_t, 4> population = {1, 2, 3, 4};
    const std::array<std::uint8_t, 8> ironManName{};
    const std::array<std::uint8_t, 7> ironManFight{};
    Require(P64XSaveExtension::Write(
        stream, population.data(), population.size(), false,
        ironManName.data(), ironManName.size(),
        ironManFight.data(), ironManFight.size(), &names),
        "P64X save failed");
    stream.position = 0;
    return stream;
}

static Utf8NamesCodec::Names ReadNames(MemoryStream& stream) {
    Utf8NamesCodec::Names loaded;
    bool hasUtf8Names = false;
    const auto result = P64XSaveExtension::Read(
        stream, SkipLegacyChunk, nullptr, loaded, hasUtf8Names);
    Require(result == P64XSaveExtension::ReadResult::Complete, "P64X load failed");
    Require(hasUtf8Names, "P64X tag 4 was not restored");
    return loaded;
}

static std::string FilterClipboard(const Utf8Text& pasted, bool playerName) {
    std::string filtered;
    Utf8PlayerNameRules::ForEachAllowedClipboardCodePoint(
        pasted, playerName, [&](char32_t codePoint) {
            return Utf8::Encode(codePoint, filtered);
        });
    return filtered;
}

int main() {
    // The production typed-input policy is field-specific: player names reject pipe,
    // while ship names retain the existing editor behavior.
    Require(!Utf8PlayerNameRules::IsAllowedInputCodePoint(U'|', true),
            "pipe was allowed as a typed player-name scalar");
    Require(Utf8PlayerNameRules::IsAllowedInputCodePoint(U'|', false),
            "ship-name input incorrectly rejected pipe");
    Require(Utf8PlayerNameRules::IsAllowedInputCodePoint(U'A', true),
            "ASCII letter was rejected");
    Require(Utf8PlayerNameRules::IsAllowedInputCodePoint(U'Ж', true),
            "Cyrillic text was rejected");
    Require(Utf8PlayerNameRules::IsAllowedInputCodePoint(U'é', true),
            "accented text was rejected");
    Require(Utf8PlayerNameRules::IsAllowedInputCodePoint(0x1F9ED, true),
            "other Unicode scalar was rejected");

    // NewGame.cpp and this test call the same production clipboard iterator.
    Utf8Text pasted;
    Require(Utf8Text::TryCreate("É|船", pasted), "valid clipboard UTF-8 was rejected");
    Require(FilterClipboard(pasted, true) == "É船",
            "player-name paste did not skip only U+007C");
    Require(FilterClipboard(pasted, false) == "É|船",
            "ship-name paste changed its historical behavior");

    Utf8Text invalidPaste;
    const std::string malformed(1, static_cast<char>(0xC0));
    Require(!Utf8Text::TryCreate(malformed, invalidPaste),
            "malformed clipboard UTF-8 was accepted");

    // The guard immediately before SetUtf8PlayerName must not invoke its callback.
    int setterCalls = 0;
    Require(!Utf8PlayerNameRules::StoreIfValid("Jean|Paul", [&]() {
        ++setterCalls;
        return true;
    }), "invalid player name passed the UI store gate");
    Require(setterCalls == 0, "SetUtf8PlayerName callback was reached for an invalid name");

    // Replacing/importing old tag-4 data remains lossless; only the new setter rejects pipe.
    Utf8NamesCodec::Names oldNames;
    oldNames.playerName = "Jean|Paul";
    oldNames.playerShipNames[0] = "Ship|Name";
    MemoryStream oldSave = WriteNames(oldNames);
    const auto loadedOldNames = ReadNames(oldSave);
    Require(loadedOldNames.playerName == "Jean|Paul",
            "P64X tag-4 import changed an existing player name");
    Require(loadedOldNames.playerShipNames[0] == "Ship|Name",
            "P64X tag-4 import changed an existing ship name");

    Utf8NamesStore store;
    Require(store.Replace(loadedOldNames), "lossless old name import failed");
    Require(store.Get().playerName == "Jean|Paul",
            "store replacement normalized an existing player name");
    Require(!store.SetPlayerName("Jean|Paul"),
            "new player-name store operation accepted U+007C");
    Require(store.Get().playerName == "Jean|Paul",
            "rejected name changed the existing value");
    Require(store.SetPlayerName("Jean-Paul"), "valid player-name store operation failed");
    Require(store.Get().playerName == "Jean-Paul", "valid name changed in the store");
    Require(store.Get().playerShipNames[0] == "Ship|Name",
            "player-name policy changed an existing ship name");

    // Legacy reset/sync/reconciliation keep their original byte/snapshot semantics.
    Utf8NamesStore legacyStore;
    Utf8NamesStore::CityLegacyNames cities{};
    Utf8NamesStore::ShipLegacyNames ships{};
    Require(legacyStore.ResetFromLegacy("Old|Captain", cities, ships), "legacy reset failed");
    Require(legacyStore.Get().playerName == "Old|Captain",
            "legacy reset changed an existing player name");
    Require(legacyStore.SyncPlayerName("Sync|Captain"), "legacy player sync failed");
    Require(legacyStore.Get().playerName == "Sync|Captain",
            "legacy sync changed an existing player name");
    std::string playerSnapshot = "Sync|Captain";
    Utf8NamesStore::CitySnapshots citySnapshots{};
    Utf8NamesStore::ShipSnapshots shipSnapshots{};
    Require(legacyStore.ReconcileFromLegacy(
        "Sync|Captain", cities, ships, playerSnapshot, citySnapshots, shipSnapshots),
        "legacy reconciliation failed");
    Require(legacyStore.Get().playerName == "Sync|Captain",
            "reconciliation changed an unchanged player name");
    Require(playerSnapshot == "Sync|Captain",
            "reconciliation changed an unchanged legacy snapshot");

    // The exact projection used by the UI is shared and uses the core code-page encoders.
    const std::string emDashProjection = Utf8NameLegacyProjection::ToBytes("A—B");
#if PIRATES_LEGACY_CODEPAGE == 1251
    Require(emDashProjection == "A-B",
            "CP1251 projection did not retain the existing font dash fallback");
#elif PIRATES_LEGACY_CODEPAGE == 1252
    std::string expectedEmDash = "A";
    expectedEmDash.push_back(static_cast<char>(0x97));
    expectedEmDash.push_back('B');
    Require(emDashProjection == expectedEmDash,
            "CP1252 projection did not use the core 0x97 em-dash mapping");
#else
#error "PIRATES_LEGACY_CODEPAGE must be 1251 or 1252"
#endif
    Require(Utf8NameLegacyProjection::ToBytes("A|B") == "A|B",
            "legacy projection rewrote a character outside the input policy");

    // Valid UTF-8 names remain byte-exact through the production P64X writer/reader.
    Utf8NamesCodec::Names safeNames;
    safeNames.playerName = "Жан-Пол";
    MemoryStream safeSave = WriteNames(safeNames);
    const auto loadedSafeNames = ReadNames(safeSave);
    Require(loadedSafeNames.playerName == safeNames.playerName,
            "valid UTF-8 name changed across save/load");

    std::cout << "ok\n";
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
        driver.write_text(DRIVER, encoding="utf-8")

        sources = [
            ROOT / "src/core/Utf8.cpp",
            ROOT / "src/core/Utf8Text.cpp",
            ROOT / "src/core/Utf8NamesCodec.cpp",
            ROOT / "src/game/Utf8NamesStore.cpp",
            ROOT / "src/game/P64XSaveExtension.cpp",
            driver,
        ]

        cls.executables = {}
        for codepage in (1251, 1252):
            executable = directory / f"player-name-pipe-{codepage}"
            result = subprocess.run(
                [
                    compiler, "-std=c++23", "-Wall", "-Wextra", "-Werror", "-pedantic",
                    f"-DPIRATES_LEGACY_CODEPAGE={codepage}",
                    "-I", str(ROOT / "src"),
                    *map(str, sources),
                    "-o", str(executable),
                ],
                capture_output=True,
                text=True,
                timeout=180,
            )
            if result.returncode != 0:
                raise AssertionError(
                    f"failed to compile production player-name sources for CP{codepage}:\n"
                    + result.stderr
                )
            cls.executables[codepage] = executable

    def test_production_player_name_rules_store_routes_and_p64x_round_trip(self):
        for codepage, executable in self.executables.items():
            with self.subTest(codepage=codepage):
                result = subprocess.run(
                    [str(executable)], capture_output=True, text=True, timeout=60
                )
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertEqual(result.stdout.strip(), "ok")


if __name__ == "__main__":
    unittest.main()
