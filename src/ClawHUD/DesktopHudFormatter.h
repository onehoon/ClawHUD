#pragma once

#include <optional>
#include <vector>

#include "HudModel.h"
#include "LibreSensorParser.h"

namespace clawhud
{
std::vector<HudTextRun> FormatDesktopHud(
    const std::optional<LibreTelemetrySnapshot>& telemetry,
    std::optional<double> displayedFps);
}
