#pragma once

#include "LibreSensorParser.h"

#include <optional>
#include <string>

namespace clawhud
{
// Synchronous one-shot call. Invoke only from a worker/non-UI thread.
std::optional<LibreTelemetrySnapshot> ReadLibreTelemetry(std::string* responseBody = nullptr) noexcept;
}
