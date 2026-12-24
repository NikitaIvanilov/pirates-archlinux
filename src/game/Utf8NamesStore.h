#pragma once

#include "core/Utf8NamesCodec.h"

#include <array>
#include <cstddef>
#include <string>
#include <string_view>

class Utf8NamesStore {
public:
    enum class LegacyEncoding {
        Windows1251,
        Windows1252,
    };

    using CityLegacyNames = std::array<std::string_view, Utf8NamesCodec::CITY_NAME_COUNT>;
    using ShipLegacyNames = std::array<std::string_view, Utf8NamesCodec::PLAYER_SHIP_NAME_COUNT>;
    using CitySnapshots = std::array<std::string, Utf8NamesCodec::CITY_NAME_COUNT>;
    using ShipSnapshots = std::array<std::string, Utf8NamesCodec::PLAYER_SHIP_NAME_COUNT>;

    explicit Utf8NamesStore(LegacyEncoding encoding = LegacyEncoding::Windows1251) noexcept;

    // Converts legacy byte strings with the explicitly selected Windows code page.
    // A failed reset clears the prior session's names rather than leaking them into a new save.
    [[nodiscard]] bool ResetFromLegacy(
        std::string_view playerName,
        const CityLegacyNames& cityNames,
        const ShipLegacyNames& shipNames);

    // Replaces the complete store only when all 137 names satisfy the codec contract.
    [[nodiscard]] bool Replace(const Utf8NamesCodec::Names& names);
    // Applies the player-name delimiter rule only to a newly edited player name.
    [[nodiscard]] bool SetPlayerName(std::string_view utf8Name);

    // Existing editors continue to produce bytes in the selected legacy code page.
    [[nodiscard]] bool SyncPlayerName(std::string_view legacyName);
    [[nodiscard]] bool SyncCityName(std::size_t index, std::string_view legacyName);
    [[nodiscard]] bool SyncPlayerShipName(std::size_t index, std::string_view legacyName);
    [[nodiscard]] bool MovePlayerShipName(std::size_t fromIndex, std::size_t toIndex);

    // Reconciles snapshots and all 137 names atomically, preserving UTF-8 names when legacy slots move.
    [[nodiscard]] bool ReconcileFromLegacy(
        std::string_view playerName,
        const CityLegacyNames& cityNames,
        const ShipLegacyNames& shipNames,
        std::string& playerSnapshot,
        CitySnapshots& citySnapshots,
        ShipSnapshots& shipSnapshots);

    [[nodiscard]] bool IsInitialized() const noexcept;
    [[nodiscard]] const Utf8NamesCodec::Names& Get() const noexcept;

private:
    [[nodiscard]] bool LegacyToUtf8(std::string_view input, std::string* output) const;

    Utf8NamesCodec::Names m_names;
    LegacyEncoding m_legacyEncoding;
    bool m_initialized = false;
};

namespace Utf8PlayerNameRules {

// Player-name input rejects the save-description delimiter; ship-name input is unchanged.
bool IsAllowedInputCodePoint(char32_t codePoint, bool playerName) noexcept;

// Store-boundary validation for newly edited player names.
bool IsValidForStorage(std::string_view playerName) noexcept;

// Keep the validation immediately in front of the actual store operation.
template <typename Store>
bool StoreIfValid(std::string_view playerName, Store&& store) {
    return IsValidForStorage(playerName) && store();
}

// Share the actual clipboard iteration and field-specific filter between the UI and tests.
// Returning false from the callback stops insertion when the editor reaches its width limit.
template <typename CodePointRange, typename Insert>
void ForEachAllowedClipboardCodePoint(
    const CodePointRange& codePoints, bool playerName, Insert&& insert) {
    for (char32_t codePoint : codePoints) {
        if (!IsAllowedInputCodePoint(codePoint, playerName)) continue;
        if (!insert(codePoint)) break;
    }
}

} // namespace Utf8PlayerNameRules
