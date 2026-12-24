#pragma once

#include "core/Utf8NamesCodec.h"

#include <cstddef>
#include <cstdint>

namespace P64XSaveExtension {

inline constexpr std::uint32_t MAGIC = 0x58343650u; // "P64X"
inline constexpr std::uint32_t TAG_END = 0;
inline constexpr std::uint32_t TAG_CITY_POPULATION = 1;
inline constexpr std::uint32_t TAG_IRON_MAN = 2;
inline constexpr std::uint32_t TAG_UTF8_NAMES = Utf8NamesCodec::P64X_TAG_UTF8_NAMES;
inline constexpr std::uint32_t TAG_IRON_MAN_FIGHT = 3;

class Stream {
public:
    virtual ~Stream() = default;
    virtual std::size_t Read(void* destination, std::size_t size) = 0;
    virtual std::size_t Write(const void* source, std::size_t size) = 0;
    virtual std::uint64_t Position() = 0;
    virtual std::uint64_t Length() = 0;
};

enum class ReadResult {
    Missing,
    Complete,
    Utf8NamesRejected, // The outer extension is sound, but tag 4 was duplicated or invalid.
    Invalid,
};

class ChunkInput {
public:
    ChunkInput(Stream& stream, std::uint32_t size);

    [[nodiscard]] bool Read(void* destination, std::size_t size);
    [[nodiscard]] bool SkipRemaining();
    [[nodiscard]] std::uint32_t Size() const noexcept;
    [[nodiscard]] std::uint32_t Remaining() const noexcept;
    [[nodiscard]] bool Failed() const noexcept;

private:
    Stream& m_stream;
    std::uint32_t m_size;
    std::uint32_t m_remaining;
    bool m_failed = false;
};

using ChunkHandler = void (*)(std::uint32_t tag, ChunkInput& chunk, void* context);

// Writes unchanged legacy chunks around tag 4 when names are supplied; rejects an invalid tag-4 payload before writing.
[[nodiscard]] bool Write(
    Stream& stream,
    const void* cityPopulation,
    std::uint32_t cityPopulationSize,
    bool ironMan,
    const void* ironManSaveName,
    std::uint32_t ironManSaveNameSize,
    const void* ironManFight,
    std::uint32_t ironManFightSize,
    const Utf8NamesCodec::Names* names);

// Bounds-checks outer chunks against the remaining file. Tag 4 is decoded into
// a temporary Names and published only after a valid zero-sized END chunk.
[[nodiscard]] ReadResult Read(
    Stream& stream,
    ChunkHandler legacyChunkHandler,
    void* legacyContext,
    Utf8NamesCodec::Names& names,
    bool& hasUtf8Names);

} // namespace P64XSaveExtension
