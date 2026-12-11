#pragma once

#include "LibreSensorParser.h"

#include <optional>
#include <string>

namespace clawhud
{
// Synchronous one-shot call. Invoke only from a worker/non-UI thread.
std::optional<LibreTelemetrySnapshot> ReadLibreTelemetry(std::string* responseBody = nullptr) noexcept;

// Composes a body reader with the production parser. Kept injectable so
// transport failure behavior is deterministic in tests and never needs Libre running.
using LibreBodyReader = std::optional<std::string>(*)();
std::optional<LibreTelemetrySnapshot> ReadLibreTelemetryWithBodyReader(
    LibreBodyReader reader, std::string* responseBody = nullptr) noexcept;
}
