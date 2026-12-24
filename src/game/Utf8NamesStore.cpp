#include "game/Utf8NamesStore.h"

#include "core/Cp1251.h"
#include "core/Utf8.h"

#include <algorithm>
#include <array>
#include <string>
#include <utility>
#include <vector>

namespace {

bool DecodeCp1252Byte(unsigned char byte, char32_t* output) {
    static constexpr char32_t SPECIAL[] = {
        0x20AC, 0xFFFD, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021,
        0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0xFFFD, 0x017D, 0xFFFD,
        0xFFFD, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
        0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0xFFFD, 0x017E, 0x0178,
    };
    if (output == nullptr) return false;
    if (byte >= 0x80 && byte <= 0x9F) {
        *output = SPECIAL[byte - 0x80];
        return *output != 0xFFFD;
    }
    *output = byte;
    return true;
}

bool ValidateNames(const Utf8NamesCodec::Names& names) {
    std::vector<std::uint8_t> payload;
    return Utf8NamesCodec::Encode(names, payload) == Utf8NamesCodec::Result::Success;
}

bool EncodeCp1252(char32_t codePoint, unsigned char* output) {
    if (output == nullptr) return false;
    if (codePoint < 0x80 || (codePoint >= 0xA0 && codePoint <= 0xFF)) {
        *output = static_cast<unsigned char>(codePoint);
        return true;
    }
    static constexpr struct {
        char32_t codePoint;
        unsigned char byte;
    } extra[] = {
        {0x20AC, 0x80}, {0x201A, 0x82}, {0x0192, 0x83}, {0x201E, 0x84},
        {0x2026, 0x85}, {0x2020, 0x86}, {0x2021, 0x87}, {0x02C6, 0x88},
        {0x2030, 0x89}, {0x0160, 0x8A}, {0x2039, 0x8B}, {0x0152, 0x8C},
        {0x017D, 0x8E}, {0x2018, 0x91}, {0x2019, 0x92}, {0x201C, 0x93},
        {0x201D, 0x94}, {0x2022, 0x95}, {0x2013, 0x96}, {0x2014, 0x97},
        {0x02DC, 0x98}, {0x2122, 0x99}, {0x0161, 0x9A}, {0x203A, 0x9B},
        {0x0153, 0x9C}, {0x017E, 0x9E}, {0x0178, 0x9F}
    };
    for (const auto& entry : extra) {
        if (entry.codePoint == codePoint) {
            *output = entry.byte;
            return true;
        }
    }
    return false;
}

} // namespace

Utf8NamesStore::Utf8NamesStore(LegacyEncoding encoding) noexcept
    : m_legacyEncoding(encoding) {
}

bool Utf8NamesStore::LegacyToUtf8(std::string_view input, std::string* output) const {
    if (output == nullptr) return false;

    std::string converted;
    converted.reserve(input.size() * 2);
    for (unsigned char byte : input) {
        char32_t codePoint = 0;
        const bool decoded = m_legacyEncoding == LegacyEncoding::Windows1251
            ? Cp1251::DecodeByte(byte, &codePoint)
            : DecodeCp1252Byte(byte, &codePoint);
        if (!decoded || codePoint == 0 || !Utf8::Encode(codePoint, converted)) {
            return false;
        }
    }
    if (converted.size() > Utf8NamesCodec::MAX_NAME_BYTES) return false;

    *output = std::move(converted);
    return true;
}

bool Utf8NamesStore::ResetFromLegacy(
    std::string_view playerName,
    const CityLegacyNames& cityNames,
    const ShipLegacyNames& shipNames) {
    m_names = Utf8NamesCodec::Names{};
    m_initialized = false;

    Utf8NamesCodec::Names converted;
    const std::string safePlayerName = Utf8PlayerNameRules::NormalizeForLegacyDescription(playerName);
    if (!LegacyToUtf8(safePlayerName, &converted.playerName)) return false;
    for (std::size_t i = 0; i < cityNames.size(); ++i) {
        if (!LegacyToUtf8(cityNames[i], &converted.cityNames[i])) return false;
    }
    for (std::size_t i = 0; i < shipNames.size(); ++i) {
        if (!LegacyToUtf8(shipNames[i], &converted.playerShipNames[i])) return false;
    }
    if (!ValidateNames(converted)) return false;

    m_names = std::move(converted);
    m_initialized = true;
    return true;
}

bool Utf8NamesStore::Replace(const Utf8NamesCodec::Names& names) {
    // Older tag-4 saves may contain '|'. Keep the complete name but repair it to
    // the safe legacy-description spelling while leaving every ship name untouched.
    Utf8NamesCodec::Names normalized = names;
    normalized.playerName = Utf8PlayerNameRules::NormalizeForLegacyDescription(normalized.playerName);
    if (!ValidateNames(normalized)) return false;
    m_names = std::move(normalized);
    m_initialized = true;
    return true;
}

bool Utf8NamesStore::SetPlayerName(std::string_view utf8Name) {
    if (!m_initialized || !Utf8PlayerNameRules::IsValidForStorage(utf8Name)) return false;
    Utf8NamesCodec::Names updated = m_names;
    updated.playerName.assign(utf8Name.data(), utf8Name.size());
    if (!ValidateNames(updated)) return false;
    m_names = std::move(updated);
    return true;
}

bool Utf8NamesStore::EncodePlayerNameToLegacy(std::string* output) const {
    if (output == nullptr || !m_initialized) return false;

    std::string converted;
    converted.reserve(m_names.playerName.size());
    std::size_t offset = 0;
    while (offset < m_names.playerName.size()) {
        char32_t codePoint = 0;
        std::size_t nextOffset = offset;
        if (Utf8::DecodeNext(m_names.playerName, offset, codePoint, nextOffset) != Utf8::DecodeStatus::Success) {
            return false;
        }
        offset = nextOffset;
        if (codePoint == U'|') codePoint = U'-';

        unsigned char legacyByte = static_cast<unsigned char>('?');
        const bool encoded = m_legacyEncoding == LegacyEncoding::Windows1251
            ? Cp1251::EncodeCodePoint(codePoint, &legacyByte)
            : EncodeCp1252(codePoint, &legacyByte);
        converted.push_back(static_cast<char>(encoded ? legacyByte : static_cast<unsigned char>('?')));
    }

    output->swap(converted);
    return true;
}

bool Utf8NamesStore::SyncCityName(std::size_t index, std::string_view legacyName) {
    if (!m_initialized || index >= m_names.cityNames.size()) return false;
    std::string converted;
    if (!LegacyToUtf8(legacyName, &converted)) return false;
    m_names.cityNames[index] = std::move(converted);
    return true;
}

bool Utf8NamesStore::SyncPlayerName(std::string_view legacyName) {
    if (!m_initialized) return false;
    const std::string safeLegacyName = Utf8PlayerNameRules::NormalizeForLegacyDescription(legacyName);
    std::string converted;
    if (!LegacyToUtf8(safeLegacyName, &converted)) return false;
    m_names.playerName = std::move(converted);
    return true;
}

bool Utf8NamesStore::SyncPlayerShipName(std::size_t index, std::string_view legacyName) {
    if (!m_initialized || index >= m_names.playerShipNames.size()) return false;
    std::string converted;
    if (!LegacyToUtf8(legacyName, &converted)) return false;
    m_names.playerShipNames[index] = std::move(converted);
    return true;
}

bool Utf8NamesStore::MovePlayerShipName(std::size_t fromIndex, std::size_t toIndex) {
    if (!m_initialized ||
        fromIndex >= m_names.playerShipNames.size() ||
        toIndex >= m_names.playerShipNames.size()) {
        return false;
    }
    Utf8NamesCodec::Names updated = m_names;
    updated.playerShipNames[toIndex] = updated.playerShipNames[fromIndex];
    if (!ValidateNames(updated)) return false;
    m_names = std::move(updated);
    return true;
}

bool Utf8NamesStore::ReconcileFromLegacy(
    std::string_view playerName,
    const CityLegacyNames& cityNames,
    const ShipLegacyNames& shipNames,
    std::string& playerSnapshot,
    CitySnapshots& citySnapshots,
    ShipSnapshots& shipSnapshots) {
    if (!m_initialized) return false;

    Utf8NamesCodec::Names reconciled = m_names;
    std::string currentPlayer = Utf8PlayerNameRules::NormalizeForLegacyDescription(playerName);
    if (currentPlayer != playerSnapshot &&
        !LegacyToUtf8(currentPlayer, &reconciled.playerName)) {
        return false;
    }

    CitySnapshots currentCities;
    for (std::size_t i = 0; i < currentCities.size(); ++i) {
        currentCities[i].assign(cityNames[i]);
        if (currentCities[i] != citySnapshots[i] &&
            !LegacyToUtf8(currentCities[i], &reconciled.cityNames[i])) {
            return false;
        }
    }

    const auto oldNames = m_names.playerShipNames;
    const auto oldSnapshots = shipSnapshots;
    std::array<bool, Utf8NamesCodec::PLAYER_SHIP_NAME_COUNT> used = {};
    ShipSnapshots currentShips;
    std::array<std::string, Utf8NamesCodec::PLAYER_SHIP_NAME_COUNT> reconciledShips;

    for (std::size_t i = 0; i < currentShips.size(); ++i) {
        currentShips[i].assign(shipNames[i]);
        if (currentShips[i] == oldSnapshots[i]) {
            reconciledShips[i] = oldNames[i];
            used[i] = true;
        }
    }

    for (std::size_t i = 0; i < currentShips.size(); ++i) {
        if (currentShips[i] == oldSnapshots[i]) continue;
        std::size_t match = oldSnapshots.size();
        if (!currentShips[i].empty()) {
            for (std::size_t j = 0; j < oldSnapshots.size(); ++j) {
                if (!used[j] && oldSnapshots[j] == currentShips[i]) {
                    match = j;
                    break;
                }
            }
        }
        if (match != oldSnapshots.size()) {
            reconciledShips[i] = oldNames[match];
            used[match] = true;
        } else if (!LegacyToUtf8(currentShips[i], &reconciledShips[i])) {
            return false;
        }
    }

    reconciled.playerShipNames = std::move(reconciledShips);
    if (!ValidateNames(reconciled)) return false;
    m_names = std::move(reconciled);
    playerSnapshot = std::move(currentPlayer);
    citySnapshots = std::move(currentCities);
    shipSnapshots = std::move(currentShips);
    return true;
}

bool Utf8NamesStore::IsInitialized() const noexcept {
    return m_initialized;
}

const Utf8NamesCodec::Names& Utf8NamesStore::Get() const noexcept {
    return m_names;
}


namespace Utf8PlayerNameRules {

bool IsAllowedInputCodePoint(char32_t codePoint) noexcept {
    return codePoint != U'|';
}

std::string NormalizeForLegacyDescription(std::string_view playerName) {
    std::string normalized(playerName);
    std::replace(normalized.begin(), normalized.end(), '|', '-');
    return normalized;
}

bool IsValidForStorage(std::string_view playerName) noexcept {
    return playerName.find('|') == std::string_view::npos;
}

} // namespace Utf8PlayerNameRules
