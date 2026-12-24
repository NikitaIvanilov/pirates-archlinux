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

int main() {
    // Keyboard input and committed IME text both reach the same scalar policy.
    Require(!Utf8PlayerNameRules::IsAllowedInputCodePoint(U'|'), "pipe was allowed as a typed scalar");
    Require(Utf8PlayerNameRules::IsAllowedInputCodePoint(U'A'), "ASCII letter was rejected");
    Require(Utf8PlayerNameRules::IsAllowedInputCodePoint(U'Ж'), "Cyrillic text was rejected");
    Require(Utf8PlayerNameRules::IsAllowedInputCodePoint(U'é'), "accented text was rejected");
    Require(Utf8PlayerNameRules::IsAllowedInputCodePoint(0x1F9ED), "other Unicode scalar was rejected");

    // Exercise the same per-code-point filtering policy used by the production paste loop.
    Utf8Text pasted;
    Require(Utf8Text::TryCreate("É|船", pasted), "valid clipboard UTF-8 was rejected");
    std::string filtered;
    for (char32_t codePoint : pasted) {
        if (!Utf8PlayerNameRules::IsAllowedInputCodePoint(codePoint)) continue;
        Require(Utf8::Encode(codePoint, filtered), "could not re-encode clipboard scalar");
    }
    Require(filtered == "É船", "clipboard filtering changed text other than U+007C");

    Utf8Text invalidPaste;
    const std::string malformed(1, static_cast<char>(0xC0));
    Require(!Utf8Text::TryCreate(malformed, invalidPaste), "malformed clipboard UTF-8 was accepted");

    // The guard used immediately before SetUtf8PlayerName must not invoke its callback.
    int setterCalls = 0;
    Require(!Utf8PlayerNameRules::StoreIfValid("Jean|Paul", [&]() {
        ++setterCalls;
        return true;
    }), "invalid player name passed the UI store gate");
    Require(setterCalls == 0, "SetUtf8PlayerName callback was reached for an invalid name");

    // Direct store writes also reject U+007C; importing an old complete name repairs it to '-'.
    Utf8NamesStore store;
    Utf8NamesCodec::Names initial;
    initial.playerShipNames[0] = "Ship|Name";
    Require(store.Replace(initial), "could not initialize UTF-8 store");
    Require(!store.SetPlayerName("Jean|Paul"), "direct player-name store accepted U+007C");
    Require(store.Get().playerName.empty(), "rejected name changed the existing value");
    Require(store.SetPlayerName("Jean-Paul"), "valid player-name store failed");
    Require(store.Get().playerName == "Jean-Paul", "valid name changed in the store");
    Require(store.Get().playerShipNames[0] == "Ship|Name", "player-name policy changed a ship name");

    // A P64X save from an older build can contain the full name with '|'. Import repairs
    // only the player name; the UTF-8 store and legacy fallback both become "Jean-Paul".
    Utf8NamesCodec::Names oldNames;
    oldNames.playerName = "Jean|Paul";
    oldNames.playerShipNames[0] = "Ship|Name";
    MemoryStream oldSave = WriteNames(oldNames);
    const auto loadedOldNames = ReadNames(oldSave);
    Utf8NamesStore imported;
    Require(imported.Replace(loadedOldNames), "old tag-4 name import failed");
    Require(imported.Get().playerName == "Jean-Paul", "old player name was not repaired");
    Require(imported.Get().playerShipNames[0] == "Ship|Name", "old ship name was modified");
    std::string legacyFallback;
    Require(imported.EncodePlayerNameToLegacy(&legacyFallback), "legacy fallback projection failed");
    Require(legacyFallback == "Jean-Paul", "legacy fallback still contains a pipe or lost the suffix");

    // Legacy reset, sync and reconciliation are also store entry points; none can retain the delimiter.
    Utf8NamesStore legacyStore;
    Utf8NamesStore::CityLegacyNames cities{};
    Utf8NamesStore::ShipLegacyNames ships{};
    Require(legacyStore.ResetFromLegacy("Old|Captain", cities, ships), "legacy reset failed");
    Require(legacyStore.Get().playerName == "Old-Captain", "legacy reset retained U+007C");
    Require(legacyStore.SyncPlayerName("Sync|Captain"), "legacy player sync failed");
    Require(legacyStore.Get().playerName == "Sync-Captain", "legacy sync retained U+007C");
    std::string playerSnapshot = "Sync|Captain";
    Utf8NamesStore::CitySnapshots citySnapshots{};
    Utf8NamesStore::ShipSnapshots shipSnapshots{};
    Require(legacyStore.ReconcileFromLegacy(
        "Reconcile|Captain", cities, ships, playerSnapshot, citySnapshots, shipSnapshots),
        "legacy reconciliation failed");
    Require(legacyStore.Get().playerName == "Reconcile-Captain", "reconciliation retained U+007C");
    Require(playerSnapshot == "Reconcile-Captain", "player snapshot was not normalized");

    // A valid no-pipe player name remains byte-exact through the production P64X writer/reader.
    Utf8NamesCodec::Names safeNames;
    safeNames.playerName = "Жан-Пол";
    MemoryStream safeSave = WriteNames(safeNames);
    const auto loadedSafeNames = ReadNames(safeSave);
    Require(loadedSafeNames.playerName == safeNames.playerName, "valid UTF-8 name changed across save/load");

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
        executable = directory / "player-name-pipe"
        driver.write_text(DRIVER, encoding="utf-8")

        sources = [
            ROOT / "src/core/Utf8.cpp",
            ROOT / "src/core/Utf8Text.cpp",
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
            raise AssertionError("failed to compile production player-name/P64X sources:\n" + result.stderr)
        cls.executable = executable

    def test_production_player_name_rules_store_routes_and_p64x_round_trip(self):
        result = subprocess.run(
            [str(self.executable)], capture_output=True, text=True, timeout=60
        )
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.stdout.strip(), "ok")


if __name__ == "__main__":
    unittest.main()
