#pragma once

#include <optional>

#include "core/TextFormat.h"

namespace Utf8FormatName {

// Convert the legacy bytes and grammatical metadata of a NameRecord into the
// typed UTF-8 formatter argument. Unsupported bytes or metadata return nullopt.
[[nodiscard]] std::optional<Utf8FormatArgument> TryCreate(const NameRecord& record);

} // namespace Utf8FormatName
