#include "LibreSensorParser.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace clawhud
{
namespace
{
using Json = nlohmann::json;
constexpr std::size_t kMaximumBodyBytes = 4 * 1024 * 1024;
constexpr std::string_view kCelsiusUnit = "\xC2\xB0" "C";

struct Sensor
{
    std::string hardware;
    std::string boardProduct;
    std::string type;
    std::string name;
    std::string id;
    std::string raw;
};

bool ReadString(const Json& node, const char* key, std::string& value)
{
    const auto it = node.find(key);
    if (it == node.end() || !it->is_string()) return false;
    value = it->get<std::string>();
    return true;
}

void Collect(const Json& node, std::string hardware, std::string boardProduct,
    std::vector<Sensor>& sensors)
{
    if (!node.is_object()) return;
    std::string ownHardware;
    if (ReadString(node, "HardwareId", ownHardware))
    {
        hardware = std::move(ownHardware);
        if (hardware == "/motherboard") ReadString(node, "Text", boardProduct);
    }

    std::string type, name, id, raw;
    if (ReadString(node, "SensorId", id) && ReadString(node, "Type", type) &&
        ReadString(node, "Text", name) && ReadString(node, "RawValue", raw))
        sensors.push_back({ hardware, boardProduct, std::move(type), std::move(name),
            std::move(id), std::move(raw) });

    const auto children = node.find("Children");
    if (children == node.end() || !children->is_array()) return;
    for (const auto& child : *children) Collect(child, hardware, boardProduct, sensors);
}

std::optional<double> Quantity(const Sensor& sensor, std::string_view type,
    std::string_view name, std::string_view hardware, std::string_view identity,
    std::string_view unit, double multiplier = 1.0)
{
    if (sensor.type != type || sensor.name != name || sensor.hardware != hardware ||
        sensor.id != identity) return std::nullopt;
    const char* begin = sensor.raw.c_str();
    char* end = nullptr;
    const double number = std::strtod(begin, &end);
    if (end == begin || !std::isfinite(number) || number < 0) return std::nullopt;
    while (*end == ' ' || *end == '\t') ++end;
    if (std::string_view(end) != unit) return std::nullopt;
    const double converted = number * multiplier;
    if (!std::isfinite(converted)) return std::nullopt;
    return converted;
}

bool UtilizationValid(const std::optional<double>& value)
{
    return value && *value <= 100.0;
}

template<class Setter>
void FirstMatch(const std::vector<Sensor>& sensors, Setter setter)
{
    for (const auto& sensor : sensors)
        if (setter(sensor)) return;
}

std::optional<double> MemoryValue(const Sensor& sensor, std::string_view type, std::string_view hardware,
    std::string_view name, std::string_view id)
{
    if (sensor.hardware != hardware || sensor.type != type || sensor.name != name || sensor.id != id)
        return std::nullopt;
    for (const auto [unit, scale] : { std::pair<std::string_view, double>{"MB", 1024.0 * 1024.0},
             {"GB", 1024.0 * 1024.0 * 1024.0} })
        if (auto value = Quantity(sensor, type, name, hardware, id, unit, scale)) return value;
    return std::nullopt;
}

std::optional<LibreTelemetrySnapshot> Parse(std::string_view body)
{
    const Json root = Json::parse(body.begin(), body.end());
    if (!root.is_object()) return std::nullopt;
    const auto children = root.find("Children");
    if (children == root.end() || !children->is_array()) return std::nullopt;
    std::vector<Sensor> sensors;
    Collect(root, {}, {}, sensors);

    LibreTelemetrySnapshot result;
    FirstMatch(sensors, [&](const Sensor& s) {
        auto v = Quantity(s, "Load", "CPU Total", "/amdcpu/0", "/amdcpu/0/load/0", "%");
        if (!v || *v > 100) return false; result.cpuUsagePercent = v; return true;
    });
    FirstMatch(sensors, [&](const Sensor& s) {
        auto v = Quantity(s, "Clock", "Cores (Average)", "/amdcpu/0", "/amdcpu/0/clock/1", "MHz");
        if (!v) return false; result.cpuClockMHz = v; return true;
    });
    FirstMatch(sensors, [&](const Sensor& s) {
        auto v = Quantity(s, "Temperature", "Core (Tctl/Tdie)", "/amdcpu/0", "/amdcpu/0/temperature/2", kCelsiusUnit);
        if (!v) return false; result.cpuTemperatureCelsius = v; return true;
    });
    FirstMatch(sensors, [&](const Sensor& s) {
        auto v = Quantity(s, "Power", "Package", "/amdcpu/0", "/amdcpu/0/power/0", "W");
        if (!v) return false; result.cpuPackageWatts = v; return true;
    });
    FirstMatch(sensors, [&](const Sensor& s) {
        if (s.boardProduct != "Gigabyte B650M K") return false;
        auto v = Quantity(s, "Fan", "Fan #1", "/lpc/it8689e/0", "/lpc/it8689e/0/fan/0", "RPM");
        if (!v) return false; result.cpuFanRpm = v; return true;
    });
    FirstMatch(sensors, [&](const Sensor& s) {
        auto v = Quantity(s, "Load", "GPU Core", "/gpu-nvidia/0", "/gpu-nvidia/0/load/0", "%");
        if (!v || *v > 100) return false; result.gpuUsagePercent = v; return true;
    });
    FirstMatch(sensors, [&](const Sensor& s) {
        auto v = Quantity(s, "Clock", "GPU Core", "/gpu-nvidia/0", "/gpu-nvidia/0/clock/0", "MHz");
        if (!v) return false; result.gpuClockMHz = v; return true;
    });
    FirstMatch(sensors, [&](const Sensor& s) {
        auto v = Quantity(s, "Temperature", "GPU Core", "/gpu-nvidia/0", "/gpu-nvidia/0/temperature/0", kCelsiusUnit);
        if (!v) return false; result.gpuTemperatureCelsius = v; return true;
    });
    FirstMatch(sensors, [&](const Sensor& s) {
        auto v = Quantity(s, "Power", "GPU Package", "/gpu-nvidia/0", "/gpu-nvidia/0/power/0", "W");
        if (!v) return false; result.gpuPackageWatts = v; return true;
    });

    std::set<std::string> fanIds;
    double fanTotal = 0;
    std::size_t fanCount = 0;
    for (const auto& s : sensors)
    {
        if (s.hardware != "/gpu-nvidia/0" || s.type != "Fan" ||
            !s.name.starts_with("GPU Fan ") || !s.id.starts_with("/gpu-nvidia/0/fan/")) continue;
        const auto value = Quantity(s, "Fan", s.name, s.hardware, s.id, "RPM");
        if (value && fanIds.insert(s.id).second) { fanTotal += *value; ++fanCount; }
    }
    if (fanCount) result.gpuFanAverageRpm = fanTotal / static_cast<double>(fanCount);

    FirstMatch(sensors, [&](const Sensor& s) {
        auto v = MemoryValue(s, "Data", "/ram", "Memory Used", "/ram/data/0");
        if (!v) return false; result.ramUsedBytes = v; return true;
    });
    FirstMatch(sensors, [&](const Sensor& s) {
        auto v = MemoryValue(s, "SmallData", "/gpu-nvidia/0", "GPU Memory Used", "/gpu-nvidia/0/smalldata/1");
        if (!v) return false; result.vramUsedBytes = v; return true;
    });
    if (!UtilizationValid(result.cpuUsagePercent)) result.cpuUsagePercent.reset();
    if (!UtilizationValid(result.gpuUsagePercent)) result.gpuUsagePercent.reset();
    return result;
}
}

std::optional<LibreTelemetrySnapshot> ParseLibreTelemetryResponse(
    unsigned statusCode, std::string_view body) noexcept
{
    if (statusCode != 200 || body.empty() || body.size() > kMaximumBodyBytes) return std::nullopt;
    try { return Parse(body); }
    catch (...) { return std::nullopt; }
}
}
