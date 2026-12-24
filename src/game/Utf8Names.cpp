#include "game/Utf8Names.h"

#include "game/GameGlobals.h"
#include "game/GameTypes.h"
#include "game/Utf8NamesStore.h"

#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>

static_assert(CITY_COUNT == static_cast<int>(Utf8NamesCodec::CITY_NAME_COUNT),
              "P64X schema v1 stores exactly 128 city names");
static_assert(FLEET_SIZE == static_cast<int>(Utf8NamesCodec::PLAYER_SHIP_NAME_COUNT),
              "P64X schema v1 stores exactly 8 player ship names");

namespace {

#ifndef PIRATES_LEGACY_CODEPAGE
#define PIRATES_LEGACY_CODEPAGE 1251
#endif
#if PIRATES_LEGACY_CODEPAGE == 1251
Utf8NamesStore s_utf8Names(Utf8NamesStore::LegacyEncoding::Windows1251);
#elif PIRATES_LEGACY_CODEPAGE == 1252
Utf8NamesStore s_utf8Names(Utf8NamesStore::LegacyEncoding::Windows1252);
#else
#error "PIRATES_LEGACY_CODEPAGE must be 1251 or 1252"
#endif
std::string s_playerLegacySnapshot;
std::array<std::string, CITY_COUNT> s_cityLegacySnapshots;
std::array<std::string, FLEET_SIZE> s_shipLegacySnapshots;

std::string LegacyBytes(const String& text) {
    const int length = text.Length();
    return length > 0 ? std::string(text.m_chars, static_cast<std::size_t>(length)) : std::string();
}

void CaptureLegacySnapshots() {
    s_playerLegacySnapshot = LegacyBytes(g_playerName.text);
    for (std::size_t i = 0; i < s_cityLegacySnapshots.size(); ++i) {
        s_cityLegacySnapshots[i] = LegacyBytes(g_cityNames[i].text);
    }
    for (std::size_t i = 0; i < s_shipLegacySnapshots.size(); ++i) {
        s_shipLegacySnapshots[i] = LegacyBytes(g_playerShipNames[i].text);
    }
}

} // namespace

bool ResetUtf8NamesFromLegacy() {
    Utf8NamesStore::CityLegacyNames cities;
    Utf8NamesStore::ShipLegacyNames ships;
    for (std::size_t i = 0; i < cities.size(); ++i) {
        const int length = g_cityNames[i].text.Length();
        cities[i] = std::string_view(g_cityNames[i].text.m_chars,
            length > 0 ? static_cast<std::size_t>(length) : 0);
    }
    for (std::size_t i = 0; i < ships.size(); ++i) {
        const int length = g_playerShipNames[i].text.Length();
        ships[i] = std::string_view(g_playerShipNames[i].text.m_chars,
            length > 0 ? static_cast<std::size_t>(length) : 0);
    }

    const std::string player = Utf8PlayerNameRules::NormalizeForLegacyDescription(LegacyBytes(g_playerName.text));
    g_playerName.text = player.c_str();
    if (!s_utf8Names.ResetFromLegacy(player, cities, ships)) {
        s_playerLegacySnapshot.clear();
        s_cityLegacySnapshots = {};
        s_shipLegacySnapshots = {};
        return false;
    }

    std::string legacyPlayerName;
    if (!s_utf8Names.EncodePlayerNameToLegacy(&legacyPlayerName)) return false;
    g_playerName.text = legacyPlayerName.c_str();
    CaptureLegacySnapshots();
    return true;
}

bool EnsureUtf8NamesInitialized() {
    return s_utf8Names.IsInitialized() || ResetUtf8NamesFromLegacy();
}

const Utf8NamesCodec::Names& GetUtf8Names() {
    return s_utf8Names.Get();
}

bool SetUtf8Names(const Utf8NamesCodec::Names& names) {
    if (!s_utf8Names.Replace(names)) return false;
    // Rebuild the legacy fallback from the authoritative names, including the safe
    // '-' spelling for saves created before the delimiter was rejected.
    std::string legacyPlayerName;
    if (!s_utf8Names.EncodePlayerNameToLegacy(&legacyPlayerName)) return false;
    g_playerName.text = legacyPlayerName.c_str();
    CaptureLegacySnapshots();
    return true;
}

bool SetUtf8PlayerName(const std::string& name, const std::string& legacyName) {
    if (!Utf8PlayerNameRules::IsValidForStorage(name) ||
        !Utf8PlayerNameRules::IsValidForStorage(legacyName) ||
        !EnsureUtf8NamesInitialized()) {
        return false;
    }

    // Validate the legacy projection against a temporary store before committing the new name.
    Utf8NamesStore updated = s_utf8Names;
    if (!updated.SetPlayerName(name)) return false;
    std::string safeLegacyName;
    if (!updated.EncodePlayerNameToLegacy(&safeLegacyName) || safeLegacyName != legacyName) {
        return false;
    }
    if (!s_utf8Names.SetPlayerName(name)) return false;

    g_playerName.text = safeLegacyName.c_str();
    s_playerLegacySnapshot = LegacyBytes(g_playerName.text);
    return true;
}

bool SyncUtf8PlayerNameFromLegacy() {
    const std::string safeLegacyName =
        Utf8PlayerNameRules::NormalizeForLegacyDescription(LegacyBytes(g_playerName.text));
    if (!EnsureUtf8NamesInitialized() || !s_utf8Names.SyncPlayerName(safeLegacyName)) {
        return false;
    }
    std::string legacyProjection;
    if (!s_utf8Names.EncodePlayerNameToLegacy(&legacyProjection)) return false;
    g_playerName.text = legacyProjection.c_str();
    s_playerLegacySnapshot = LegacyBytes(g_playerName.text);
    return true;
}

bool SyncUtf8PlayerShipNameFromLegacy(int index) {
    if (index < 0 || index >= FLEET_SIZE || !EnsureUtf8NamesInitialized()) return false;
    if (!s_utf8Names.SyncPlayerShipName(
            static_cast<std::size_t>(index),
            LegacyBytes(g_playerShipNames[index].text))) {
        return false;
    }
    s_shipLegacySnapshots[static_cast<std::size_t>(index)] =
        LegacyBytes(g_playerShipNames[index].text);
    return true;
}

std::string GetUtf8PlayerShipName(int index) {
    if (index < 0 || index >= FLEET_SIZE || !EnsureUtf8NamesInitialized()) return {};
    return s_utf8Names.Get().playerShipNames[static_cast<std::size_t>(index)];
}

bool SetUtf8PlayerShipName(int index, const std::string& name) {
    if (index < 0 || index >= FLEET_SIZE || !EnsureUtf8NamesInitialized()) return false;
    Utf8NamesCodec::Names updated = s_utf8Names.Get();
    updated.playerShipNames[static_cast<std::size_t>(index)] = name;
    if (!s_utf8Names.Replace(updated)) return false;
    s_shipLegacySnapshots[static_cast<std::size_t>(index)] =
        LegacyBytes(g_playerShipNames[index].text);
    return true;
}

bool SetUtf8PlayerShipName(int index, const std::string& name, const std::string& legacyName) {
    if (index < 0 || index >= FLEET_SIZE || !EnsureUtf8NamesInitialized()) return false;
    Utf8NamesCodec::Names updated = s_utf8Names.Get();
    updated.playerShipNames[static_cast<std::size_t>(index)] = name;
    if (!s_utf8Names.Replace(updated)) return false;
    g_playerShipNames[index].text = legacyName.c_str();
    g_playerShipNames[index].gender = 0;
    g_playerShipNames[index].plural = 0;
    s_shipLegacySnapshots[static_cast<std::size_t>(index)] =
        LegacyBytes(g_playerShipNames[index].text);
    return true;
}

bool MoveUtf8PlayerShipName(int fromIndex, int toIndex) {
    if (fromIndex < 0 || fromIndex >= FLEET_SIZE ||
        toIndex < 0 || toIndex >= FLEET_SIZE ||
        !EnsureUtf8NamesInitialized()) {
        return false;
    }
    if (!s_utf8Names.MovePlayerShipName(
            static_cast<std::size_t>(fromIndex),
            static_cast<std::size_t>(toIndex))) {
        return false;
    }
    // AssignShipName has already moved the corresponding byte-oriented legacy name.
    s_shipLegacySnapshots[static_cast<std::size_t>(toIndex)] =
        LegacyBytes(g_playerShipNames[toIndex].text);
    return true;
}

bool ReconcileUtf8NamesWithLegacy() {
    if (!EnsureUtf8NamesInitialized()) return false;
    Utf8NamesStore::CityLegacyNames cities;
    Utf8NamesStore::ShipLegacyNames ships;
    for (std::size_t i = 0; i < cities.size(); ++i) {
        cities[i] = LegacyBytes(g_cityNames[i].text);
    }
    for (std::size_t i = 0; i < ships.size(); ++i) {
        ships[i] = LegacyBytes(g_playerShipNames[i].text);
    }
    const std::string player = Utf8PlayerNameRules::NormalizeForLegacyDescription(LegacyBytes(g_playerName.text));
    if (!s_utf8Names.ReconcileFromLegacy(
            player, cities, ships, s_playerLegacySnapshot, s_cityLegacySnapshots, s_shipLegacySnapshots)) {
        return false;
    }
    std::string legacyProjection;
    if (!s_utf8Names.EncodePlayerNameToLegacy(&legacyProjection)) return false;
    g_playerName.text = legacyProjection.c_str();
    s_playerLegacySnapshot = LegacyBytes(g_playerName.text);
    return true;
}
