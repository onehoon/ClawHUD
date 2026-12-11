#pragma once

#include <optional>
#include <string_view>

namespace clawhud
{
struct LibreTelemetrySnapshot
{
    std::optional<double> cpuUsagePercent;
    std::optional<double> cpuClockMHz;
    std::optional<double> cpuTemperatureCelsius;
    std::optional<double> cpuPackageWatts;
    std::optional<double> cpuFanRpm;
    std::optional<double> gpuUsagePercent;
    std::optional<double> gpuClockMHz;
    std::optional<double> gpuTemperatureCelsius;
    std::optional<double> gpuPackageWatts;
    std::optional<double> gpuFanAverageRpm;
    std::optional<double> ramUsedBytes;
    std::optional<double> vramUsedBytes;
};

// Parses a successful HTTP response. Only HTTP 200 and bodies up to 4 MiB are
// accepted. A valid document may yield a partial snapshot.
std::optional<LibreTelemetrySnapshot> ParseLibreTelemetryResponse(
    unsigned statusCode, std::string_view body) noexcept;
}
