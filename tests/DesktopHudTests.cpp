#include "DesktopHudFormatter.h"
#include "DesktopTelemetryController.h"

#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <functional>
#include <iostream>
#include <mutex>
#include <thread>

using namespace clawhud;
using namespace std::chrono_literals;

namespace
{
bool Check(bool condition, const char* message)
{
    if (!condition) std::cerr << "FAILED: " << message << '\n';
    return condition;
}

bool WaitFor(std::condition_variable& cv, std::mutex& mutex,
    const std::function<bool()>& predicate)
{
    std::unique_lock lock(mutex);
    return cv.wait_for(lock, 5s, predicate);
}

bool WaitForSnapshot(DesktopTelemetryController& controller,
    const std::function<bool(const std::optional<LibreTelemetrySnapshot>&)>& predicate)
{
    for (int attempt = 0; attempt < 400; ++attempt)
    {
        if (predicate(controller.Snapshot())) return true;
        Sleep(10);
    }
    return false;
}
}

int main()
{
    bool ok = true;
    LibreTelemetrySnapshot all;
    all.cpuUsagePercent = 42.4; all.cpuClockMHz = 4200;
    all.cpuTemperatureCelsius = 67; all.cpuPackageWatts = 88;
    all.cpuFanRpm = 1500; all.gpuUsagePercent = 99;
    all.gpuClockMHz = 2500; all.gpuTemperatureCelsius = 70;
    all.gpuPackageWatts = 300; all.gpuFanAverageRpm = 0;
    all.ramUsedBytes = 16.25 * 1024 * 1024 * 1024;
    all.vramUsedBytes = 8.0 * 1024 * 1024 * 1024;
    const auto allRuns = FormatDesktopHud(all, 120.2);
    ok &= Check(JoinHudRuns(allRuns) ==
        L"120FPS | CPU 42% 4200MHz 67\u00B0C 88W 1500RPM | GPU 99% 2500MHz 70\u00B0C 300W 0RPM | RAM 16.3GB | VRAM 8.0GB",
        "desktop order, rounding, Unicode units, and zero fan");
    ok &= Check(JoinHudRuns(FormatDesktopHud(std::nullopt, 60.0)) == L"60FPS",
        "FPS-only on unavailable Libre");
    LibreTelemetrySnapshot partial; partial.cpuUsagePercent = 0;
    partial.gpuFanAverageRpm = 0; partial.cpuPackageWatts = NAN;
    ok &= Check(JoinHudRuns(FormatDesktopHud(partial, std::nullopt)) ==
        L"CPU 0% | GPU 0RPM", "zero retained and invalid values omitted");
    ok &= Check(FormatDesktopHud(std::nullopt, std::nullopt).empty(),
        "empty telemetry has no fabricated values");

    std::mutex mutex;
    std::condition_variable cv;
    std::atomic<int> calls{};
    bool release = false;
    bool releaseFresh = false;
    bool releaseShutdown = false;
    DesktopTelemetryController controller([&]() -> std::optional<LibreTelemetrySnapshot>
    {
        std::unique_lock lock(mutex);
        const int call = ++calls;
        cv.notify_all();
        if (call == 1) cv.wait(lock, [&] { return release; });
        if (call == 2) cv.wait(lock, [&] { return releaseFresh; });
        if (call == 4) cv.wait(lock, [&] { return releaseShutdown; });
        LibreTelemetrySnapshot value; value.cpuUsagePercent = 10 + call;
        return value;
    });
    controller.Start();
    ok &= Check(WaitFor(cv, mutex, [&] { return calls == 1; }),
        "worker samples immediately");
    std::atomic<bool> pauseReturned{};
    std::thread pauser([&]
    {
        controller.Pause();
        pauseReturned = true;
    });
    for (int attempt = 0; attempt < 50 && !pauseReturned; ++attempt) Sleep(10);
    ok &= Check(pauseReturned && !controller.Active() && !controller.Snapshot(),
        "pause returns while an in-flight reader remains blocked");
    controller.Start();
    ok &= Check(calls == 1, "restart leaves the existing reader in flight");
    { std::lock_guard lock(mutex); release = true; }
    cv.notify_all();
    ok &= Check(WaitFor(cv, mutex, [&] { return calls == 2; }),
        "fresh generation starts after the old request finishes");
    ok &= Check(!controller.Snapshot(), "old in-flight result is not published");
    { std::lock_guard lock(mutex); releaseFresh = true; }
    cv.notify_all();
    ok &= Check(WaitForSnapshot(controller, [&](const auto& value)
        { return value && value->cpuUsagePercent == 12; }),
        "old generation is discarded and fresh sample publishes");
    pauser.join();
    controller.Pause();
    ok &= Check(!controller.Snapshot(), "pause clears current snapshot");
    controller.Start();
    ok &= Check(WaitForSnapshot(controller, [&](const auto& value)
        { return calls >= 3 && value && value->cpuUsagePercent == 13; }),
        "repeated start after pause samples immediately");
    const auto current = controller.Snapshot();
    ok &= Check(current && current->cpuUsagePercent == 13,
        "successful poll replaces prior state");
    ok &= Check(WaitFor(cv, mutex, [&] { return calls == 4; }),
        "worker continues its polling cadence");
    std::atomic<bool> shutdownReturned{};
    std::thread shutdowner([&]
    {
        controller.Shutdown();
        shutdownReturned = true;
    });
    for (int attempt = 0; attempt < 30 && !shutdownReturned; ++attempt) Sleep(10);
    ok &= Check(!shutdownReturned, "shutdown waits for the bounded in-flight read");
    { std::lock_guard lock(mutex); releaseShutdown = true; }
    cv.notify_all();
    shutdowner.join();
    ok &= Check(shutdownReturned, "shutdown joins the worker");
    ok &= Check(!controller.Snapshot(), "final stop clears snapshot");

    std::atomic<int> reads{};
    std::atomic<int> concurrent{};
    std::atomic<int> maximumConcurrent{};
    DesktopTelemetryController polling([&]() -> std::optional<LibreTelemetrySnapshot>
    {
        const int now = ++concurrent;
        int max = maximumConcurrent.load();
        while (now > max && !maximumConcurrent.compare_exchange_weak(max, now)) {}
        const int read = ++reads;
        Sleep(15);
        --concurrent;
        if (read == 3) return std::nullopt;
        LibreTelemetrySnapshot value;
        value.cpuUsagePercent = read == 1 ? 11.0 : read == 2 ? 22.0 : 44.0;
        if (read == 1) value.gpuUsagePercent = 33.0;
        return value;
    });
    polling.Start();
    ok &= Check(WaitForSnapshot(polling, [](const auto& value)
        { return value && value->cpuUsagePercent == 11 && value->gpuUsagePercent == 33; }),
        "first successful poll published");
    polling.Start();
    ok &= Check(reads == 1, "repeated start is idempotent");
    ok &= Check(WaitForSnapshot(polling, [](const auto& value)
        { return value && value->cpuUsagePercent == 22 && !value->gpuUsagePercent; }),
        "partial poll replaces the complete snapshot");
    ok &= Check(WaitForSnapshot(polling, [&](const auto& value)
        { return reads >= 3 && !value; }), "failed poll clears hardware data");
    ok &= Check(WaitForSnapshot(polling, [&](const auto& value)
        { return reads >= 4 && value && value->cpuUsagePercent == 44; }),
        "poll recovers after an unavailable response");
    ok &= Check(maximumConcurrent == 1, "HTTP reader calls never overlap");
    polling.Shutdown();
    return ok ? 0 : 1;
}
