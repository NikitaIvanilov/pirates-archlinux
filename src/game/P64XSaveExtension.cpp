#include "game/P64XSaveExtension.h"

#include <array>
#include <limits>
#include <utility>
#include <vector>

namespace P64XSaveExtension {
namespace {

constexpr std::size_t SKIP_BUFFER_SIZE = 256;

bool ReadExact(Stream& stream, void* destination, std::size_t size) {
    return size == 0 || stream.Read(destination, size) == size;
}

bool WriteExact(Stream& stream, const void* source, std::size_t size) {
    return size == 0 || stream.Write(source, size) == size;
}

bool WriteChunk(Stream& stream, std::uint32_t tag, const void* data, std::uint32_t size) {
    return WriteExact(stream, &tag, sizeof(tag)) &&
           WriteExact(stream, &size, sizeof(size)) &&
           WriteExact(stream, data, size);
}

bool SkipBytes(Stream& stream, std::uint32_t size) {
    std::array<unsigned char, SKIP_BUFFER_SIZE> skipped{};
    while (size != 0) {
        const std::size_t step = size < skipped.size() ? size : skipped.size();
        if (!ReadExact(stream, skipped.data(), step)) return false;
        size -= static_cast<std::uint32_t>(step);
    }
    return true;
}

} // namespace

ChunkInput::ChunkInput(Stream& stream, std::uint32_t size)
    : m_stream(stream), m_size(size), m_remaining(size) {
}

bool ChunkInput::Read(void* destination, std::size_t size) {
    if (m_failed || size > m_remaining || (destination == nullptr && size != 0)) {
        m_failed = true;
        return false;
    }
    if (!ReadExact(m_stream, destination, size)) {
        m_failed = true;
        return false;
    }
    m_remaining -= static_cast<std::uint32_t>(size);
    return true;
}

bool ChunkInput::SkipRemaining() {
    if (m_failed) return false;
    std::array<unsigned char, SKIP_BUFFER_SIZE> skipped{};
    while (m_remaining != 0) {
        const std::size_t step = m_remaining < skipped.size() ? m_remaining : skipped.size();
        if (!Read(skipped.data(), step)) return false;
    }
    return true;
}

std::uint32_t ChunkInput::Size() const noexcept {
    return m_size;
}

std::uint32_t ChunkInput::Remaining() const noexcept {
    return m_remaining;
}

bool ChunkInput::Failed() const noexcept {
    return m_failed;
}

bool Write(
    Stream& stream,
    const void* cityPopulation,
    std::uint32_t cityPopulationSize,
    bool ironMan,
    const void* ironManSaveName,
    std::uint32_t ironManSaveNameSize,
    const void* ironManFight,
    std::uint32_t ironManFightSize,
    const Utf8NamesCodec::Names* names) {
    if ((cityPopulation == nullptr && cityPopulationSize != 0) ||
        (ironMan && ((ironManSaveName == nullptr && ironManSaveNameSize != 0) ||
                     (ironManFight == nullptr && ironManFightSize != 0)))) {
        return false;
    }

    std::vector<std::uint8_t> utf8Payload;
    if (names != nullptr &&
        (Utf8NamesCodec::Encode(*names, utf8Payload) != Utf8NamesCodec::Result::Success ||
         utf8Payload.size() > std::numeric_limits<std::uint32_t>::max())) {
        // Validate the complete UTF-8 payload before writing the P64X magic or any legacy chunks.
        return false;
    }

    if (!WriteExact(stream, &MAGIC, sizeof(MAGIC)) ||
        !WriteChunk(stream, TAG_CITY_POPULATION, cityPopulation, cityPopulationSize)) {
        return false;
    }
    if (ironMan &&
        !WriteChunk(stream, TAG_IRON_MAN, ironManSaveName, ironManSaveNameSize)) {
        return false;
    }
    if (names != nullptr &&
        !WriteChunk(
            stream, TAG_UTF8_NAMES, utf8Payload.data(),
            static_cast<std::uint32_t>(utf8Payload.size()))) {
        return false;
    }
    if (ironMan &&
        !WriteChunk(stream, TAG_IRON_MAN_FIGHT, ironManFight, ironManFightSize)) {
        return false;
    }
    return WriteChunk(stream, TAG_END, nullptr, 0);
}

ReadResult Read(
    Stream& stream,
    ChunkHandler legacyChunkHandler,
    void* legacyContext,
    Utf8NamesCodec::Names& names,
    bool& hasUtf8Names) {
    hasUtf8Names = false;

    const std::uint64_t initialPosition = stream.Position();
    const std::uint64_t fileLength = stream.Length();
    if (initialPosition > fileLength || fileLength - initialPosition < sizeof(MAGIC)) {
        return ReadResult::Missing;
    }

    std::uint32_t magic = 0;
    if (!ReadExact(stream, &magic, sizeof(magic)) || magic != MAGIC) {
        return ReadResult::Missing;
    }

    bool tagSeen = false;
    bool tagRejected = false;
    bool havePendingNames = false;
    Utf8NamesCodec::Names pendingNames;

    for (;;) {
        const std::uint64_t position = stream.Position();
        const std::uint64_t length = stream.Length();
        if (position > length || length - position < 8) return ReadResult::Invalid;

        std::uint32_t tag = 0;
        std::uint32_t size = 0;
        if (!ReadExact(stream, &tag, sizeof(tag)) ||
            !ReadExact(stream, &size, sizeof(size))) {
            return ReadResult::Invalid;
        }

        const std::uint64_t payloadPosition = stream.Position();
        const std::uint64_t currentLength = stream.Length();
        if (payloadPosition > currentLength || size > currentLength - payloadPosition) {
            return ReadResult::Invalid;
        }

        if (tag == TAG_END) {
            if (size != 0) return ReadResult::Invalid;
            if (tagRejected) return ReadResult::Utf8NamesRejected;
            if (tagSeen && havePendingNames) {
                names = std::move(pendingNames);
                hasUtf8Names = true;
            }
            return ReadResult::Complete;
        }

        if (tag == TAG_UTF8_NAMES) {
            if (tagSeen) {
                tagRejected = true;
                if (!SkipBytes(stream, size)) return ReadResult::Invalid;
                continue;
            }

            tagSeen = true;
            if (size > Utf8NamesCodec::MAX_PAYLOAD_BYTES) {
                tagRejected = true;
                if (!SkipBytes(stream, size)) return ReadResult::Invalid;
                continue;
            }

            std::vector<std::uint8_t> payload(size);
            if (!ReadExact(stream, payload.data(), payload.size())) return ReadResult::Invalid;
            if (Utf8NamesCodec::Decode(payload, pendingNames) ==
                Utf8NamesCodec::Result::Success) {
                havePendingNames = true;
            } else {
                tagRejected = true;
            }
            continue;
        }

        ChunkInput chunk(stream, size);
        if (legacyChunkHandler != nullptr) {
            legacyChunkHandler(tag, chunk, legacyContext);
        }
        if (!chunk.SkipRemaining()) return ReadResult::Invalid;
    }
}

} // namespace P64XSaveExtension
