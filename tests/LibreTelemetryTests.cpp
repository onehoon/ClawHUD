#include "LibreHttpClient.h"
#include "LibreSensorParser.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

using namespace clawhud;

namespace
{
bool Check(bool condition, const char* message)
{
    if (condition) return true;
    std::cerr << "FAILED: " << message << '\n';
    return false;
}

constexpr const char* kFixture = R"json({
 "Text":"Sensor","Children":[
  {"Text":"Gigabyte B650M K","HardwareId":"/motherboard","Children":[
   {"Text":"ITE IT8689E","HardwareId":"/lpc/it8689e/0","Children":[
    {"Text":"Fans","Children":[
     {"Text":"Fan #1","Type":"Fan","SensorId":"/lpc/it8689e/0/fan/0","RawValue":"1497 RPM"},
     {"Text":"Fan #2","Type":"Fan","SensorId":"/lpc/it8689e/0/fan/1","RawValue":"1098 RPM"},
     {"Text":"Fan #3","Type":"Fan","SensorId":"/lpc/it8689e/0/fan/2","RawValue":"1094 RPM"}]}
   ]},
   {"Text":"AMD Ryzen 5 7600","HardwareId":"/amdcpu/0","Children":[
    {"Text":"CPU Total","Type":"Load","SensorId":"/amdcpu/0/load/0","RawValue":"5.1 %"},
    {"Text":"Cores (Average)","Type":"Clock","SensorId":"/amdcpu/0/clock/1","RawValue":"3733 MHz"},
    {"Text":"Cores (Average Effective)","Type":"Clock","SensorId":"/amdcpu/0/clock/2","RawValue":"264 MHz"},
    {"Text":"Core (Tctl/Tdie)","Type":"Temperature","SensorId":"/amdcpu/0/temperature/2","RawValue":"48.8 \u00b0C"},
    {"Text":"Package","Type":"Power","SensorId":"/amdcpu/0/power/0","RawValue":"30.2 W"}]},
   {"Text":"Memory","HardwareId":"/ram","Children":[
    {"Text":"Memory Used","Type":"Data","SensorId":"/ram/data/0","RawValue":"13.7 GB"}]},
   {"Text":"NVIDIA GPU","HardwareId":"/gpu-nvidia/0","Children":[
    {"Text":"GPU Core","Type":"Load","SensorId":"/gpu-nvidia/0/load/0","RawValue":"31 %"},
    {"Text":"GPU Core","Type":"Clock","SensorId":"/gpu-nvidia/0/clock/0","RawValue":"210 MHz"},
    {"Text":"GPU Core","Type":"Temperature","SensorId":"/gpu-nvidia/0/temperature/0","RawValue":"36 \u00b0C"},
    {"Text":"GPU Hot Spot","Type":"Temperature","SensorId":"/gpu-nvidia/0/temperature/2","RawValue":"46 \u00b0C"},
    {"Text":"GPU Package","Type":"Power","SensorId":"/gpu-nvidia/0/power/0","RawValue":"12.4 W"},
    {"Text":"GPU Memory Used","Type":"SmallData","SensorId":"/gpu-nvidia/0/smalldata/1","RawValue":"1698 MB"},
    {"Text":"GPU Fan 1","Type":"Fan","SensorId":"/gpu-nvidia/0/fan/1","RawValue":"0 RPM"},
    {"Text":"GPU Fan 2","Type":"Fan","SensorId":"/gpu-nvidia/0/fan/2","RawValue":"1200 RPM"},
    {"Text":"GPU Fan 3","Type":"Fan","SensorId":"/gpu-nvidia/0/fan/3","RawValue":"1800 RPM"},
    {"Text":"GPU Fan 1","Type":"Control","SensorId":"/gpu-nvidia/0/control/1","RawValue":"100 %"},
    {"Text":"GPU Memory","Type":"Load","SensorId":"/gpu-nvidia/0/load/3","RawValue":"14 %"},
    {"Text":"GPU Bus","Type":"Load","SensorId":"/gpu-nvidia/0/load/3","RawValue":"99 %"},
    {"Text":"D3D Dedicated Memory Used","Type":"SmallData","SensorId":"/gpu-nvidia/0/smalldata/3","RawValue":"500 MB"}]},
   {"Text":"AMD iGPU","HardwareId":"/gpu-amd/0","Children":[
    {"Text":"GPU Core","Type":"Load","SensorId":"/gpu-amd/0/load/0","RawValue":"99 %"}]},
   {"Text":"Other board fans","HardwareId":"/lpc/other/0","Children":[
    {"Text":"Fan #1","Type":"Fan","SensorId":"/lpc/other/0/fan/0","RawValue":"4000 RPM"}]},
   {"Text":"Virtual memory","HardwareId":"/ram","Children":[
    {"Text":"Virtual Memory Used","Type":"Data","SensorId":"/ram/data/2","RawValue":"9 GB"}]}
  ]}
 ]
})json";

struct RawSensor
{
    std::string hardware;
    std::string board;
    std::string type;
    std::string name;
    std::string id;
    std::string value;
};

void CollectRawSensors(const nlohmann::json& node, std::string hardware,
    std::string board, std::vector<RawSensor>& output)
{
    if (!node.is_object()) return;
    if (node.contains("HardwareId") && node["HardwareId"].is_string())
    {
        hardware = node["HardwareId"].get<std::string>();
        if (hardware == "/motherboard" && node.contains("Text") && node["Text"].is_string())
            board = node["Text"].get<std::string>();
    }
    if (node.contains("SensorId") && node["SensorId"].is_string() &&
        node.contains("Type") && node["Type"].is_string() &&
        node.contains("Text") && node["Text"].is_string() &&
        node.contains("RawValue") && node["RawValue"].is_string())
        output.push_back({ hardware, board, node["Type"].get<std::string>(),
            node["Text"].get<std::string>(), node["SensorId"].get<std::string>(),
            node["RawValue"].get<std::string>() });
    if (node.contains("Children") && node["Children"].is_array())
        for (const auto& child : node["Children"])
            CollectRawSensors(child, hardware, board, output);
}

const RawSensor* FindRaw(const std::vector<RawSensor>& sensors, std::string_view hardware,
    std::string_view type, std::string_view name, std::string_view id,
    std::string_view board = {})
{
    for (const auto& sensor : sensors)
        if (sensor.hardware == hardware && sensor.type == type && sensor.name == name &&
            sensor.id == id && (board.empty() || sensor.board == board)) return &sensor;
    return nullptr;
}

std::optional<double> RawQuantity(const RawSensor* sensor, std::string_view unit,
    double multiplier = 1.0)
{
    if (!sensor) return std::nullopt;
    char* end = nullptr;
    const double number = std::strtod(sensor->value.c_str(), &end);
    if (end == sensor->value.c_str() || !std::isfinite(number) || number < 0)
        return std::nullopt;
    while (*end == ' ' || *end == '\t') ++end;
    if (std::string_view(end) != unit) return std::nullopt;
    return number * multiplier;
}

bool Matches(std::optional<double> actual, std::optional<double> expected)
{
    return actual && expected && std::abs(*actual - *expected) <=
        1e-6 * (std::max)(1.0, std::abs(*expected));
}

std::optional<std::string> UnavailableBodyReader()
{
    return std::nullopt;
}

std::optional<std::string> ThrowingBodyReader()
{
    throw std::runtime_error("simulated transport failure");
}

int Live()
{
    std::string json;
    const auto value = ReadLibreTelemetry(&json);
    if (!value) { std::cerr << "Libre reader returned no snapshot\n"; return 1; }
    const auto& s = *value;
    std::vector<RawSensor> rawSensors;
    try { CollectRawSensors(nlohmann::json::parse(json), {}, {}, rawSensors); }
    catch (...) { std::cerr << "Live HTTP response is not valid JSON\n"; return 1; }
    const auto raw = [&](std::string_view hw, std::string_view type, std::string_view name,
        std::string_view id, std::string_view unit, double scale = 1.0,
        std::string_view board = {}) {
        return RawQuantity(FindRaw(rawSensors, hw, type, name, id, board), unit, scale);
    };
    std::set<std::string> fanIds;
    double fanSum = 0;
    std::size_t fanCount = 0;
    for (const auto& sensor : rawSensors)
    {
        if (sensor.hardware != "/gpu-nvidia/0" || sensor.type != "Fan" ||
            !sensor.name.starts_with("GPU Fan ") ||
            !sensor.id.starts_with("/gpu-nvidia/0/fan/") || !fanIds.insert(sensor.id).second) continue;
        if (auto rpm = RawQuantity(&sensor, "RPM")) { fanSum += *rpm; ++fanCount; }
    }
    const std::optional<double> rawFanAverage = fanCount
        ? std::optional<double>(fanSum / static_cast<double>(fanCount)) : std::nullopt;
    const double mib = 1024.0 * 1024.0;
    const bool matchesRaw =
        Matches(s.cpuUsagePercent, raw("/amdcpu/0", "Load", "CPU Total", "/amdcpu/0/load/0", "%")) &&
        Matches(s.cpuClockMHz, raw("/amdcpu/0", "Clock", "Cores (Average)", "/amdcpu/0/clock/1", "MHz")) &&
        Matches(s.cpuTemperatureCelsius, raw("/amdcpu/0", "Temperature", "Core (Tctl/Tdie)", "/amdcpu/0/temperature/2", "\xC2\xB0" "C")) &&
        Matches(s.cpuPackageWatts, raw("/amdcpu/0", "Power", "Package", "/amdcpu/0/power/0", "W")) &&
        Matches(s.cpuFanRpm, raw("/lpc/it8689e/0", "Fan", "Fan #1", "/lpc/it8689e/0/fan/0", "RPM", 1.0, "Gigabyte B650M K")) &&
        Matches(s.gpuUsagePercent, raw("/gpu-nvidia/0", "Load", "GPU Core", "/gpu-nvidia/0/load/0", "%")) &&
        Matches(s.gpuClockMHz, raw("/gpu-nvidia/0", "Clock", "GPU Core", "/gpu-nvidia/0/clock/0", "MHz")) &&
        Matches(s.gpuTemperatureCelsius, raw("/gpu-nvidia/0", "Temperature", "GPU Core", "/gpu-nvidia/0/temperature/0", "\xC2\xB0" "C")) &&
        Matches(s.gpuPackageWatts, raw("/gpu-nvidia/0", "Power", "GPU Package", "/gpu-nvidia/0/power/0", "W")) &&
        Matches(s.gpuFanAverageRpm, rawFanAverage) &&
        Matches(s.ramUsedBytes, raw("/ram", "Data", "Memory Used", "/ram/data/0", "GB", 1024.0 * 1024.0 * 1024.0)) &&
        Matches(s.vramUsedBytes, raw("/gpu-nvidia/0", "SmallData", "GPU Memory Used", "/gpu-nvidia/0/smalldata/1", "MB", mib));
    if (!Check(matchesRaw, "all 12 mapped metrics match independently extracted RawValue fields")) return 1;
    std::cout << "Compared all 12 mapped metrics against raw HTTP JSON fields (" << json.size() << " bytes).\n";
    std::cout << "CPU usage=" << (s.cpuUsagePercent ? std::to_string(*s.cpuUsagePercent) : "missing")
              << "% clock=" << (s.cpuClockMHz ? std::to_string(*s.cpuClockMHz) : "missing")
              << " MHz temp=" << (s.cpuTemperatureCelsius ? std::to_string(*s.cpuTemperatureCelsius) : "missing")
              << " C power=" << (s.cpuPackageWatts ? std::to_string(*s.cpuPackageWatts) : "missing")
              << " W fan=" << (s.cpuFanRpm ? std::to_string(*s.cpuFanRpm) : "missing") << " RPM\n"
              << "GPU usage=" << (s.gpuUsagePercent ? std::to_string(*s.gpuUsagePercent) : "missing")
              << "% clock=" << (s.gpuClockMHz ? std::to_string(*s.gpuClockMHz) : "missing")
              << " MHz temp=" << (s.gpuTemperatureCelsius ? std::to_string(*s.gpuTemperatureCelsius) : "missing")
              << " C power=" << (s.gpuPackageWatts ? std::to_string(*s.gpuPackageWatts) : "missing")
              << " W fan-average=" << (s.gpuFanAverageRpm ? std::to_string(*s.gpuFanAverageRpm) : "missing")
              << " RPM RAM=" << (s.ramUsedBytes ? std::to_string(*s.ramUsedBytes) : "missing")
              << " bytes VRAM=" << (s.vramUsedBytes ? std::to_string(*s.vramUsedBytes) : "missing") << " bytes\n";
    return s.cpuUsagePercent && s.cpuClockMHz && s.cpuTemperatureCelsius && s.cpuPackageWatts &&
        s.cpuFanRpm && s.gpuUsagePercent && s.gpuClockMHz && s.gpuTemperatureCelsius &&
        s.gpuPackageWatts && s.gpuFanAverageRpm && s.ramUsedBytes && s.vramUsedBytes ? 0 : 2;
}
}

int main(int argc, char** argv)
{
    if (argc == 2 && std::string(argv[1]) == "--live") return Live();
    bool ok = true;
    ok &= Check(!ReadLibreTelemetryWithBodyReader(&UnavailableBodyReader),
        "unavailable transport returns no snapshot without a running Libre service");
    ok &= Check(!ReadLibreTelemetryWithBodyReader(nullptr), "missing body reader returns no snapshot");
    ok &= Check(!ReadLibreTelemetryWithBodyReader(&ThrowingBodyReader),
        "transport exceptions are converted to no snapshot");
    const auto parsed = ParseLibreTelemetryResponse(200, kFixture);
    ok &= Check(parsed.has_value(), "actual-shape fixture parses");
    if (parsed)
    {
        const auto& s = *parsed;
        ok &= Check(s.cpuUsagePercent == 5.1, "CPU total load scoped by hardware and identity");
        ok &= Check(s.cpuClockMHz == 3733, "CPU average clock chosen over effective clock");
        ok &= Check(s.cpuTemperatureCelsius == 48.8, "CPU Tctl/Tdie mapped");
        ok &= Check(s.cpuPackageWatts == 30.2, "CPU package power mapped");
        ok &= Check(s.cpuFanRpm == 1497, "only board CPU Fan #1 mapped");
        ok &= Check(s.gpuUsagePercent == 31 && s.gpuClockMHz == 210, "GPU core load and clock mapped");
        ok &= Check(s.gpuTemperatureCelsius == 36, "GPU core temperature excludes hotspot");
        ok &= Check(s.gpuPackageWatts == 12.4, "GPU package power mapped");
        ok &= Check(s.gpuFanAverageRpm == 1000, "three GPU fans average and zero RPM counts");
        ok &= Check(s.ramUsedBytes == 13.7 * 1024 * 1024 * 1024, "RAM GB converted to binary bytes");
        ok &= Check(s.vramUsedBytes == 1698.0 * 1024 * 1024, "GPU MB converted to binary bytes");
    }
    const auto escapedTemperatures = ParseLibreTelemetryResponse(200,
        R"json({"Children":[{"HardwareId":"/amdcpu/0","Children":[{"Type":"Temperature","Text":"Core (Tctl/Tdie)","SensorId":"/amdcpu/0/temperature/2","RawValue":"48.8 \u00b0C"}]},{"HardwareId":"/gpu-nvidia/0","Children":[{"Type":"Temperature","Text":"GPU Core","SensorId":"/gpu-nvidia/0/temperature/0","RawValue":"36.2 \u00b0C"}]}]})json");
    ok &= Check(escapedTemperatures && escapedTemperatures->cpuTemperatureCelsius == 48.8 &&
        escapedTemperatures->gpuTemperatureCelsius == 36.2,
        "CPU and GPU temperatures parse UTF-8 units from independently escaped JSON");
    ok &= Check(!ParseLibreTelemetryResponse(201, kFixture), "only HTTP 200 accepted");
    ok &= Check(!ParseLibreTelemetryResponse(200, "{bad"), "malformed JSON returns no snapshot");
    ok &= Check(!ParseLibreTelemetryResponse(200, R"({"Text":"Sensor"})"), "invalid root returns no snapshot");
    ok &= Check(!ParseLibreTelemetryResponse(200, std::string(4 * 1024 * 1024 + 1, ' ')), "oversized response rejected");
    ok &= Check(!ParseLibreTelemetryResponse(200, ""), "empty response rejected");

    const auto partial = ParseLibreTelemetryResponse(200,
        R"({"Children":[{"HardwareId":"/amdcpu/0","Children":[{"Type":"Load","Text":"CPU Total","SensorId":"/amdcpu/0/load/0","RawValue":"0 %"}]}]})");
    ok &= Check(partial && partial->cpuUsagePercent == 0 && !partial->gpuUsagePercent,
        "valid zero preserved in partial snapshot");
    const auto invalid = ParseLibreTelemetryResponse(200,
        R"({"Children":[{"HardwareId":"/amdcpu/0","Children":[{"Type":"Load","Text":"CPU Total","SensorId":"/amdcpu/0/load/0","RawValue":"101 %"}]}]})");
    ok &= Check(invalid && !invalid->cpuUsagePercent, "out-of-range utilization omitted");
    const auto badUnit = ParseLibreTelemetryResponse(200,
        R"({"Children":[{"HardwareId":"/gpu-nvidia/0","Children":[{"Type":"Power","Text":"GPU Package","SensorId":"/gpu-nvidia/0/power/0","RawValue":"20 mW"}]}]})");
    ok &= Check(badUnit && !badUnit->gpuPackageWatts, "wrong units omitted");
    const auto noFan = ParseLibreTelemetryResponse(200,
        R"({"Children":[{"HardwareId":"/gpu-nvidia/0","Children":[{"Type":"Fan","Text":"GPU Fan 1","SensorId":"/gpu-nvidia/0/fan/1","RawValue":"invalid RPM"}]}]})");
    ok &= Check(noFan && !noFan->gpuFanAverageRpm, "invalid and missing fan readings omitted");
    const auto otherBoardFan = ParseLibreTelemetryResponse(200,
        R"({"Children":[{"Text":"Other B650 board","HardwareId":"/motherboard","Children":[{"HardwareId":"/lpc/it8689e/0","Children":[{"Type":"Fan","Text":"Fan #1","SensorId":"/lpc/it8689e/0/fan/0","RawValue":"1500 RPM"}]}]}]})");
    ok &= Check(otherBoardFan && !otherBoardFan->cpuFanRpm, "CPU fan mapping is limited to the confirmed board");
    const auto oneFan = ParseLibreTelemetryResponse(200,
        R"({"Children":[{"HardwareId":"/gpu-nvidia/0","Children":[{"Type":"Fan","Text":"GPU Fan 1","SensorId":"/gpu-nvidia/0/fan/1","RawValue":"0 RPM"}]}]})");
    ok &= Check(oneFan && oneFan->gpuFanAverageRpm == 0, "one GPU RPM channel includes valid zero");
    const auto twoFans = ParseLibreTelemetryResponse(200,
        R"({"Children":[{"HardwareId":"/gpu-nvidia/0","Children":[{"Type":"Fan","Text":"GPU Fan 1","SensorId":"/gpu-nvidia/0/fan/1","RawValue":"600 RPM"},{"Type":"Fan","Text":"GPU Fan 2","SensorId":"/gpu-nvidia/0/fan/2","RawValue":"1200 RPM"}]}]})");
    ok &= Check(twoFans && twoFans->gpuFanAverageRpm == 900, "two GPU RPM channels average dynamically");
    const auto dupFans = ParseLibreTelemetryResponse(200,
        R"({"Children":[{"HardwareId":"/gpu-nvidia/0","Children":[{"Type":"Fan","Text":"GPU Fan 1","SensorId":"/gpu-nvidia/0/fan/1","RawValue":"600 RPM"},{"Type":"Fan","Text":"GPU Fan 2","SensorId":"/gpu-nvidia/0/fan/1","RawValue":"1800 RPM"}]}]})");
    ok &= Check(dupFans && dupFans->gpuFanAverageRpm == 600, "duplicate fan SensorId is not double-counted");
    ok &= Check(partial && !partial->cpuFanRpm, "missing motherboard CPU fan remains absent");
    return ok ? 0 : 1;
}
