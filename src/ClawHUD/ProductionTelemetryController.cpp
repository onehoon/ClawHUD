#include "ProductionTelemetryController.h"

#include "ProductionTargetPolicy.h"
#include "MsiEcTelemetryReader.h"
#include "RuntimeLogger.h"
#include "WindowsMemoryTelemetry.h"

#include <algorithm>
#include <iomanip>
#include <array>
#include <chrono>
#include <sstream>
#include <string>

namespace clawhud
{
namespace
{
constexpr UINT kUsageSamplingIntervalMs = 1000;
constexpr UINT kBatteryHudTimerIntervalMs = 5000;
constexpr UINT kPresentMonFpsSamplingIntervalMs = 500;

void Log(const std::wstring& message)
{
    RuntimeLogger::Log(RuntimeLogLevel::Info, message);
}
}

ProductionTelemetryController::ProductionTelemetryController(
    PresentMonTelemetryProvider& provider)
    : provider_(provider)
{
}

void ProductionTelemetryController::Bind(HWND messageWindow,
    std::function<void()> requestRender)
{
    messageWindow_ = messageWindow;
    requestRender_ = std::move(requestRender);
}

bool ProductionTelemetryController::ConfigureDeviceSensors(
    HudSensorSupport sensors, MsiEcFanLayout fanLayout,
    MsiEcBatteryCurrentEncoding batteryEncoding,
    TelemetrySourcePolicy telemetrySource, bool batterySampling) noexcept
{
    if (samplingActive_ || sensorSupportConfigured_ || ecClient_)
        return false;
    sensorSupport_ = sensors;
    fanLayout_ = fanLayout;
    batteryEncoding_ = batteryEncoding;
    telemetrySource_ = telemetrySource;
    batterySamplingEnabled_ = batterySampling;
    sensorSupportConfigured_ = true;
    return true;
}

bool ProductionTelemetryController::ConfigureA8TelemetryEvidence(bool enabled) noexcept
{
    return a8TelemetryEvidence_.Configure(enabled);
}

bool ProductionTelemetryController::ConfigureA8AdlxPower(bool enabled) noexcept
{
    if (samplingActive_ || a8AdlxPowerReader_)
        return false;
    return a8AdlxPowerSession_.Configure(enabled);
}

void ProductionTelemetryController::InitializeA8TelemetryEvidence()
{
    if (!a8TelemetryEvidence_.Enabled())
        return;

    A8TelemetryStartupState startup;
    startup.providerReady = provider_.Ready();
    startup.systemReady = provider_.SystemReady();
    startup.processReady = provider_.ProcessReady();
    startup.ecSensors = sensorSupport_;
    startup.apuPowerConfigured = a8AdlxPowerSession_.Enabled();
    if (startup.providerReady)
    {
        const auto plan = BuildPresentMonSystemQueryPlan(
            provider_.Capabilities(), HudGpuVendor::Amd);
        startup.gpuTargetStatus = plan.gpuTargetStatus;
        startup.gpuTargetMatchCount = plan.gpuTargetMatchCount;
        startup.gpuDeviceId = plan.gpuDeviceId;
        startup.systemMetricBound.fill(false);
        const auto setBound = [&](SystemMetricSlot slot, std::size_t index)
        {
            startup.systemMetricBound[index] = std::any_of(
                plan.bindings.begin(), plan.bindings.end(),
                [slot](const auto& binding) { return binding.slot == slot; });
        };
        setBound(SystemMetricSlot::CpuUsage, 0);
        setBound(SystemMetricSlot::CpuFrequency, 1);
        setBound(SystemMetricSlot::GpuUsage, 2);
        setBound(SystemMetricSlot::GpuFrequency, 3);
        setBound(SystemMetricSlot::GpuPower, 4);
        setBound(SystemMetricSlot::GpuMemoryUsed, 5);
    }
    LogA8TelemetryEvidence(a8TelemetryEvidence_.Start(startup));
}

void ProductionTelemetryController::FillSnapshot(HudTelemetrySnapshot& snapshot) const
{
    aggregator_.FillSnapshot(snapshot);
    snapshot.presentMonDisplayedFps = latestProcessFps_;
    snapshot.fpsSamplingTargetActive = ResolveProductionFpsTargetPid(
        visibilityMode_, alwaysFpsTarget_.TargetProcessId(),
        inGameForegroundProcessId_) != 0;
    if (!UsesClawHardwareTelemetry(telemetrySource_) ||
        !batterySamplingEnabled_)
        return;
    if (latestPower_)
    {
        snapshot.batteryPercent = latestPower_->batteryPercent;
        snapshot.onBattery = latestPower_->onBattery.value_or(false);
        if (snapshot.onBattery)
            snapshot.remainingMinutes = latestPower_->remainingMinutes;
    }
}

MsiEcHudTelemetry ProductionTelemetryController::ReadEcTelemetry()
{
    if (!UsesClawHardwareTelemetry(telemetrySource_))
        return {};
    // Session-level failures only abort the current sample. EcHelperClient has
    // already closed its own broken transport and kept the launch attempt
    // consumed, so this controller must not call Close() here: that would re-arm
    // an automatic runas on the next 1 s sample. A new elevated helper lifetime
    // begins only via ReleaseEcHelper() at an explicit boundary.
    const bool onBattery = latestPower_ &&
        latestPower_->onBattery.value_or(false);
    return ReadMsiEcHudTelemetry(sensorSupport_, onBattery, [this]() -> EcHelperClient&
    {
        if (!ecClient_)
            ecClient_ = std::make_unique<EcHelperClient>();
        return *ecClient_;
    }, fanLayout_, batteryEncoding_);
}

void ProductionTelemetryController::SampleSystemEc()
{
    if (!UsesClawHardwareTelemetry(telemetrySource_))
        return;
    if (a8AdlxPowerSession_.Enabled())
    {
        AdlxPowerReadResult result;
        bool readAttempted = false;
        if (a8AdlxPowerSession_.NeedsInitialization())
        {
            if (!a8AdlxPowerReader_)
                a8AdlxPowerReader_ = std::make_unique<AmdAdlxPowerTelemetry>();
            const auto status = a8AdlxPowerReader_->Initialize();
            a8AdlxPowerSession_.RecordInitialization(status);
            result.status = status;
        }
        if (a8AdlxPowerSession_.Ready())
        {
            result = a8AdlxPowerReader_->ReadPowerW();
            readAttempted = true;
        }
        aggregator_.IngestApuPower(result.status == AdlxPowerStatus::Ok && result.watts &&
            *result.watts >= 0 ? result.watts : std::nullopt);
        if (a8TelemetryEvidence_.Enabled())
            LogA8TelemetryEvidence(a8TelemetryEvidence_.ObserveApuPower(result,
                readAttempted, std::chrono::milliseconds(kUsageSamplingIntervalMs)));
    }
    const auto freshEcTelemetry = ReadEcTelemetry();
    if (a8TelemetryEvidence_.Enabled())
    {
        LogA8TelemetryEvidence(a8TelemetryEvidence_.ObserveEc(freshEcTelemetry,
            std::chrono::milliseconds(kUsageSamplingIntervalMs)));
        LogA8TelemetryEvidence(a8TelemetryEvidence_.ObserveBatteryDischarge(
            freshEcTelemetry, std::chrono::milliseconds(kUsageSamplingIntervalMs)));
    }
    const bool onBattery = latestPower_ &&
        latestPower_->onBattery.value_or(false);
    const auto historyBefore = batteryEstimator_.SampleCount();
    if (onBattery && !batteryEcOnDc_)
    {
        batteryEcReadyLogged_ = false;
        RuntimeLogger::Log(RuntimeLogLevel::Debug,
            L"[BatteryEC] DC sampling started");
    }
    if (!onBattery && batteryEcOnDc_)
    {
        batteryEcReadyLogged_ = false;
        RuntimeLogger::Log(RuntimeLogLevel::Debug,
            L"[BatteryEC] history reset reason=ac-connected");
    }
    if (onBattery && historyBefore != 0 &&
        !freshEcTelemetry.batteryDischargePowerW)
    {
        batteryEstimator_.Reset();
        batteryEcReadyLogged_ = false;
        RuntimeLogger::Log(RuntimeLogLevel::Debug,
            L"[BatteryEC] history reset reason=invalid-sample");
    }
    else
        batteryEstimator_.Observe(onBattery, freshEcTelemetry.batteryDischargePowerW,
            BatteryPowerEstimator::Clock::now());
    if (batteryEstimator_.Ready() && !batteryEcReadyLogged_)
    {
        batteryEcReadyLogged_ = true;
        RuntimeLogger::Log(RuntimeLogLevel::Debug,
            L"[BatteryEC] estimator ready");
    }
    batteryEcOnDc_ = onBattery;
    aggregator_.IngestEc(freshEcTelemetry);
    const bool systemPollAttempted = a8TelemetryEvidence_.Enabled() &&
        provider_.SystemReady();
    const auto system = provider_.ReadSystem();
    const auto rawSystemMemoryUsedBytes = ReadSystemMemoryUsedBytes();
    if (a8TelemetryEvidence_.Enabled())
    {
        LogA8TelemetryEvidence(a8TelemetryEvidence_.ObserveSystem(
            system, systemPollAttempted,
            std::chrono::milliseconds(kUsageSamplingIntervalMs)));
        LogA8TelemetryEvidence(a8TelemetryEvidence_.ObserveSystemMemory(
            rawSystemMemoryUsedBytes,
            std::chrono::milliseconds(kUsageSamplingIntervalMs)));
    }
    HudSystemTelemetryInput systemInput = MakeHudSystemTelemetryInput(
        system, rawSystemMemoryUsedBytes);
    aggregator_.IngestSystem(systemInput);
    if (requestRender_)
        requestRender_();
}

void ProductionTelemetryController::SampleBattery()
{
    if (!batterySamplingEnabled_ ||
        !UsesClawHardwareTelemetry(telemetrySource_))
        return;
    latestPower_ = ReadWindowsPowerTelemetry();
    if (a8TelemetryEvidence_.Enabled())
        LogA8TelemetryEvidence(a8TelemetryEvidence_.ObserveBattery(latestPower_,
            std::chrono::milliseconds(kBatteryHudTimerIntervalMs)));
    if (!latestPower_)
    {
        batteryEstimator_.Reset();
    }
    else
    {
        const auto ecEstimate = batteryEstimator_.EstimateRemainingMinutes(
            latestPower_->remainingCapacityMWh);
        latestPower_->remainingMinutes = ecEstimate;
        if (a8TelemetryEvidence_.Enabled())
        {
            const bool dc = latestPower_->onBattery == std::optional<bool>{ true };
            const bool eligible = dc && batteryEstimator_.Ready();
            LogA8TelemetryEvidence(a8TelemetryEvidence_.ObserveRemainingTime(
                ecEstimate, eligible,
                std::chrono::milliseconds(kBatteryHudTimerIntervalMs)));
        }
        std::wostringstream batteryLog;
        batteryLog << L"[BatteryEC] source="
            << (ecEstimate ? L"EC" : L"none")
            << L" history=" << batteryEstimator_.SampleCount()
            << L" averageW=";
        if (const auto average = batteryEstimator_.AveragePowerW())
            batteryLog << std::fixed << std::setprecision(2) << *average;
        else
            batteryLog << L"unavailable";
        batteryLog << L" remainingCapacityMWh="
            << latestPower_->remainingCapacityMWh.value_or(0)
            << L" remainingMinutes="
            << latestPower_->remainingMinutes.value_or(0);
        RuntimeLogger::Log(RuntimeLogLevel::Debug, batteryLog.str());
    }
    if (requestRender_)
        requestRender_();
}

void ProductionTelemetryController::StartBaseSampling()
{
    if (samplingActive_)
        return;
    samplingActive_ = true;
    Log(L"Production telemetry sampling started");
    if (!UsesClawHardwareTelemetry(telemetrySource_))
        return;
    SampleSystemEc();
    SetTimer(messageWindow_, kEcHudTimerId, kUsageSamplingIntervalMs, nullptr);
    SampleBattery();
    SetTimer(messageWindow_, kBatteryHudTimerId, kBatteryHudTimerIntervalMs, nullptr);
}

void ProductionTelemetryController::SampleFps()
{
    const bool alwaysMode = visibilityMode_ == HudVisibilityMode::Always;
    const DWORD processId = ResolveProductionFpsTargetPid(
        visibilityMode_, alwaysFpsTarget_.TargetProcessId(),
        inGameForegroundProcessId_);
    const auto now = GetTickCount64();
    if (!processId)
    {
        if (latestProcessFps_)
            Log(L"[PresentMonFPS] target-cleared");
        latestProcessFps_.reset();
        fpsStaleHold_.Reset();
        provider_.ReadProcess(0);
        return;
    }
    const auto snapshot = provider_.ReadProcess(processId);
    const std::optional<double> freshFps =
        snapshot ? snapshot->displayedFps : std::nullopt;
    if (a8TelemetryEvidence_.Enabled())
        LogA8TelemetryEvidence(a8TelemetryEvidence_.ObserveFps(processId,
            freshFps, provider_.ProcessReady(),
            std::chrono::milliseconds(kPresentMonFpsSamplingIntervalMs)));
    std::optional<double> targetFps;
    if (alwaysMode)
    {
        // Reject a result that no longer belongs to the current foreground PID
        // and never fall back to a background/In-Game Only game PID.
        alwaysFpsTarget_.AcceptSample(processId, freshFps);
        targetFps = alwaysFpsTarget_.DisplayedFps();
    }
    else
    {
        targetFps = freshFps;
    }
    // Retain the last valid FPS across brief same-PID misses; PID changes and
    // holds older than 2 s are discarded inside the stale hold.
    const bool wasHeld = latestProcessFps_ && !targetFps;
    latestProcessFps_ = fpsStaleHold_.Observe(processId, targetFps, now);
    if (wasHeld && !latestProcessFps_)
        RuntimeLogger::Log(RuntimeLogLevel::Debug,
            L"[PresentMonFPS] pid=" + std::to_wstring(processId) +
            L" stale-expired");
    if (now - lastFpsCompareLogTick_ >= 1000)
    {
        lastFpsCompareLogTick_ = now;
        const auto fpsText = [](const std::optional<double>& value)
        {
            if (!value)
                return std::wstring(L"NA");
            std::wostringstream stream;
            stream << std::fixed << std::setprecision(2) << *value;
            return stream.str();
        };
        std::wstring line = L"[PresentMonFPS] pid=" + std::to_wstring(processId);
        if (snapshot && snapshot->swapChainAddress)
        {
            wchar_t address[19]{};
            swprintf_s(address, L"0x%016llX",
                static_cast<unsigned long long>(*snapshot->swapChainAddress));
            line += L" swap=" + std::wstring(address);
        }
        const std::optional<double> displayed =
            snapshot ? snapshot->displayedFps : std::nullopt;
        const std::optional<double> presented =
            snapshot ? snapshot->presentedFps : std::nullopt;
        line += L" displayed=" + fpsText(displayed) +
            L" presented=" + fpsText(presented);
        if (displayed && presented)
        {
            std::wostringstream delta;
            delta << std::fixed << std::setprecision(2)
                << (*displayed - *presented);
            line += L" delta=" + delta.str();
        }
        RuntimeLogger::Log(RuntimeLogLevel::Debug, line);
    }
    if (requestRender_)
        requestRender_();
}

void ProductionTelemetryController::StartFpsSampling()
{
    if (!provider_.Ready() ||
        !provider_.ProcessReady())
    {
        RuntimeLogger::Log(RuntimeLogLevel::Debug,
            L"[PresentMonFPS] provider-unavailable");
        return;
    }
    SampleFps();
    SetTimer(messageWindow_, kPresentMonFpsTimerId,
        kPresentMonFpsSamplingIntervalMs, nullptr);
}

void ProductionTelemetryController::StopFpsSampling(bool clearTarget)
{
    KillTimer(messageWindow_, kPresentMonFpsTimerId);
    if (clearTarget)
    {
        (void)provider_.ReadProcess(0);
        latestProcessFps_.reset();
        fpsStaleHold_.Reset();
    }
}

void ProductionTelemetryController::StopSamplingTimersAndFps()
{
    KillTimer(messageWindow_, kEcHudTimerId);
    KillTimer(messageWindow_, kBatteryHudTimerId);
    StopFpsSampling();
}

void ProductionTelemetryController::ResetSamplingState(const wchar_t* reason)
{
    const bool wasActive = samplingActive_;
    // Sampling / aggregator / battery state only. A healthy (or launch-suppressed)
    // elevated EC helper is deliberately left owned here: transient sampling gates
    // (HUD hidden, suspend, visibility reconciliation) must not drop it and force
    // a fresh UAC prompt when sampling resumes. Explicit helper-lifetime
    // boundaries call ReleaseEcHelper() separately.
    aggregator_.Reset();
    latestPower_.reset();
    batteryEstimator_.Reset();
    batteryEcOnDc_ = false;
    batteryEcReadyLogged_ = false;
    samplingActive_ = false;
    if (wasActive)
        Log(L"Production telemetry sampling stopped reason=" + std::wstring(reason));
}

void ProductionTelemetryController::ReleaseEcHelper()
{
    if (!ecClient_)
        return;
    ecClient_->Close();
    ecClient_.reset();
}

void ProductionTelemetryController::ReleaseA8AdlxPower()
{
    if (a8AdlxPowerReader_)
    {
        a8AdlxPowerReader_->Shutdown();
        a8AdlxPowerReader_.reset();
    }
    a8AdlxPowerSession_.EndLifetime();
}

void ProductionTelemetryController::SetVisibilityMode(HudVisibilityMode mode,
    DWORD currentForegroundProcessId)
{
    // Mode switching only changes FPS target authority; it never creates or
    // destroys the shared PresentMon API2 provider path.
    visibilityMode_ = mode;
    alwaysFpsTarget_.Release();
    latestProcessFps_.reset();
    fpsStaleHold_.Reset();
    // The FPS authority changed. Release the PID-bound PresentMon query too, so
    // the next authority rebuilds tracking/query state even when it happens to
    // reuse the same numeric PID for a different process generation (a game
    // target change observed while Always was active never released it). The
    // shared process tracking is reference-counted, so this only drops the FPS
    // query's hold and never disturbs a concurrent render-verification lease.
    (void)provider_.ReadProcess(0);
    if (mode == HudVisibilityMode::Always)
    {
        // Adopt the currently known foreground PID immediately instead of
        // waiting for the next foreground-change event. ClawHUD's own runtime /
        // Settings frontend is never a valid Always FPS target (it would show
        // ClawHUD measuring its own UI), so it sanitizes to PID 0.
        alwaysFpsTarget_.SetForegroundProcess(
            ResolveAlwaysFpsForegroundTarget(currentForegroundProcessId));
    }
}

void ProductionTelemetryController::OnForegroundProcessChanged(DWORD rawProcessId)
{
    // A ClawHUD-owned foreground process (native runtime or Settings frontend)
    // must never become the Always FPS target; it sanitizes to PID 0 so the FPS
    // metric goes unavailable while the HUD itself stays visible.
    const DWORD processId = ResolveAlwaysFpsForegroundTarget(rawProcessId);
    if (alwaysFpsTarget_.SetForegroundProcess(processId) &&
        visibilityMode_ == HudVisibilityMode::Always)
    {
        // Foreground PID changed: the previous PID's FPS is invalid
        // immediately, never leaking across the target change, and the
        // same-PID stale hold must not carry it either. No extra render
        // here; the normal visibility/sampling path performs the HUD
        // update.
        latestProcessFps_.reset();
        fpsStaleHold_.Reset();
        Log(L"[PresentMonFPS] mode=Always foregroundPid=" +
            std::to_wstring(processId) + L" fps-invalidated");

        // A zero target means ClawHUD itself, a centrally excluded app, or no
        // foreground. Redraw once at the transition so a previously rendered
        // game's FPS cannot remain visible until unrelated telemetry arrives.
        if (processId == 0 && requestRender_)
            requestRender_();
    }
}

void ProductionTelemetryController::SetInGameForegroundProcess(DWORD processId)
{
    // No numeric-PID early return: the caller (GameSessionController) only
    // calls this for a genuine ForegroundGameTargetAction::SetEligible - a new
    // exact GameProcessInstance. Windows PID reuse can make that a *different*
    // process generation while the numeric PID stays the same, so gating on
    // PID equality here would silently keep a prior generation's stale FPS.
    inGameForegroundProcessId_ = processId;
    // An FPS value retained for the previous target must never be displayed
    // for the new one. The same-PID stale hold is only meant to bridge brief
    // misses for one unchanged target. But this target keeps changing under
    // Always mode too (game detection is visibility-mode independent), so
    // only invalidate the shared FPS state/query when InGameOnly is actually
    // its active authority - Always mode's FPS must stay fully decoupled from
    // game-detection transitions.
    if (InGameTargetChangeInvalidatesFps(visibilityMode_))
    {
        latestProcessFps_.reset();
        fpsStaleHold_.Reset();
        // PresentMonProcessTelemetry only rebuilds its target-bound query when
        // the numeric PID actually changes; PID reuse (same PID, new process
        // generation) would otherwise keep the old generation's frame-metric
        // tracking/query alive. Releasing the target here forces the next
        // ReadProcess(processId) in SampleFps() to retarget cleanly.
        (void)provider_.ReadProcess(0);
    }
    Log(L"[PresentMonFPS] mode=InGameOnly targetPid=" +
        std::to_wstring(processId));
}

void ProductionTelemetryController::ClearInGameForegroundProcess()
{
    if (inGameForegroundProcessId_ == 0)
        return;
    inGameForegroundProcessId_ = 0;
    if (InGameTargetChangeInvalidatesFps(visibilityMode_))
    {
        latestProcessFps_.reset();
        fpsStaleHold_.Reset();
        (void)provider_.ReadProcess(0);
    }
    Log(L"[PresentMonFPS] mode=InGameOnly target-cleared");
}
}
