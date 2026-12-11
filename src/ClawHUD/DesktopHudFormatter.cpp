#include "DesktopHudFormatter.h"

#include <cmath>
#include <limits>
#include <string>
#include <utility>

namespace clawhud
{
namespace
{
std::optional<std::wstring> IntegerMetric(std::optional<double> value,
    double minimum, double maximum)
{
    if (!value || !std::isfinite(*value) || *value < minimum || *value > maximum)
        return std::nullopt;
    return std::to_wstring(static_cast<long long>(std::llround(*value)));
}

void Add(std::vector<HudTextRun>& runs, HudSegmentKind kind,
    std::wstring label, std::wstring value)
{
    if (!value.empty()) runs.push_back({kind, std::move(label), std::move(value),
        HudMetricReservePolicy::Desktop});
}

std::wstring Quantity(std::optional<double> value, double min, double max,
    std::wstring_view suffix)
{
    const auto rounded = IntegerMetric(value, min, max);
    return rounded ? *rounded + std::wstring(suffix) : std::wstring{};
}

std::wstring Memory(std::optional<double> bytes)
{
    if (!bytes || !std::isfinite(*bytes) || *bytes < 0 ||
        *bytes > static_cast<double>(std::numeric_limits<std::uint64_t>::max()))
        return {};
    const double gb = *bytes / (1024.0 * 1024.0 * 1024.0);
    if (!std::isfinite(gb) || gb > 1.0e12) return {};
    const auto tenths = static_cast<long long>(std::llround(gb * 10.0));
    return std::to_wstring(tenths / 10) + L"." +
        std::to_wstring(std::abs(tenths % 10)) + L"GB";
}
}

std::vector<HudTextRun> FormatDesktopHud(
    const std::optional<LibreTelemetrySnapshot>& telemetry,
    std::optional<double> displayedFps)
{
    std::vector<HudTextRun> runs;
    Add(runs, HudSegmentKind::Graphics, L"",
        Quantity(displayedFps, 0, 100000, L"FPS"));
    if (!telemetry) return runs;
    const auto& t = *telemetry;
    std::wstring cpu;
    auto append = [&cpu](std::wstring value)
    { if (!value.empty()) { if (!cpu.empty()) cpu += L" "; cpu += value; } };
    append(Quantity(t.cpuUsagePercent, 0, 100, L"%"));
    append(Quantity(t.cpuClockMHz, 0, 100000, L"MHz"));
    append(Quantity(t.cpuTemperatureCelsius, -100, 250, L"\u00B0C"));
    append(Quantity(t.cpuPackageWatts, 0, 5000, L"W"));
    append(Quantity(t.cpuFanRpm, 0, 100000, L"RPM"));
    Add(runs, HudSegmentKind::Cpu, L"CPU", std::move(cpu));
    std::wstring gpu;
    auto appendGpu = [&gpu](std::wstring value)
    { if (!value.empty()) { if (!gpu.empty()) gpu += L" "; gpu += value; } };
    appendGpu(Quantity(t.gpuUsagePercent, 0, 100, L"%"));
    appendGpu(Quantity(t.gpuClockMHz, 0, 100000, L"MHz"));
    appendGpu(Quantity(t.gpuTemperatureCelsius, -100, 250, L"\u00B0C"));
    appendGpu(Quantity(t.gpuPackageWatts, 0, 5000, L"W"));
    appendGpu(Quantity(t.gpuFanAverageRpm, 0, 100000, L"RPM"));
    Add(runs, HudSegmentKind::Gpu, L"GPU", std::move(gpu));
    Add(runs, HudSegmentKind::Ram, L"RAM", Memory(t.ramUsedBytes));
    Add(runs, HudSegmentKind::Vram, L"VRAM", Memory(t.vramUsedBytes));
    return runs;
}
}
