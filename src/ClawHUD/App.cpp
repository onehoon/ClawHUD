#include "App.h"
#include "A8TelemetryEvidence.h"
#include "DesktopHudFormatter.h"

#include "SettingsFrontendLauncher.h"
#include "Tweaks/IntelVrr/IntelVrrResultStore.h"
#include "SupportedHardware.h"
#include "PresentMonRuntimeStartupPolicy.h"
#include "ClawHudUpdateSource.h"
#include "StartupTaskRegistration.h"
#include "RuntimeLogger.h"
#include "Version.h"
#include "ProductionTargetPolicy.h"
#include "RuntimeControlWireMapping.h"
#include "RuntimeLifecyclePolicy.h"
#include "SuspendResumePolicy.h"
#include "ProcessLiveness.h"
#include "HudSettingsStore.h"
#include "GameDetection/DebugObservationController.h"

#include <Velopack.hpp>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <iomanip>
#include <memory>
#include <cwctype>
#include <sstream>
#include <string>
#include <thread>

namespace
{
// Win32 SetTimer id for the suspend/resume HUD recovery retry. App-internal
// message-loop wiring; the pure retry policy is in SuspendResumePolicy.h.
constexpr UINT_PTR kResumeRecoveryTimerId = 5;
constexpr wchar_t kInstanceMutexName[] = L"Local\\ClawHUD.SingleInstance";

void Log(const std::wstring& message)
{
    clawhud::RuntimeLogger::Log(clawhud::RuntimeLogLevel::Info, message);
}

using clawhud::ProcessAlive;

int ReportManagedStartupFailure(clawhud::ManagedStartupExitCode code)
{
    const int exitCode = clawhud::ToProcessExitCode(code);
    clawhud::RuntimeLogger::Log(clawhud::RuntimeLogLevel::Error,
        std::wstring(L"Managed startup failed reason=") +
        clawhud::ManagedStartupFailureReason(code) +
        L" exitCode=" + std::to_wstring(exitCode));
    return exitCode;
}

}

App::App(HINSTANCE instance, clawhud::LaunchMode launchMode)
    : instance_(instance), launchMode_(launchMode), runtimeMessageWindow_(*this),
      tray_(TrayActions{[this] { OpenSettings(); }, [this] { Exit(); }})
{
    clawhud::RuntimeLogger::Initialize();
    wchar_t path[MAX_PATH]{}; const DWORD length = GetModuleFileNameW(instance_, path, ARRAYSIZE(path));
    executablePath_.assign(path, length);
    LoadHudSettings();
    hudController_.SetPresentationStatisticsDiagnosticsEnabled(debugLoggingEnabled_);
    hudController_.SetRenderCallback(
        [this](bool allowHidden) { RenderProductionHud(allowHidden); });
    gameSession_.SetHooks(MakeGameSessionHooks());
    productionTelemetry_.SyncVisibilityMode(hudController_.Options().visibilityMode);
    clawhud::RuntimeLogger::SetDebugLogging(debugLoggingEnabled_);
    Log(L"ClawHUD started version=" CLAWHUD_VERSION L" pid=" +
        std::to_wstring(GetCurrentProcessId()) + L" launchMode=" +
        clawhud::LaunchModeName(launchMode_));
    clawhud::RuntimeLogger::Log(clawhud::RuntimeLogLevel::Debug,
        L"Runtime settings HUDEnabled=" + std::to_wstring(hudController_.Enabled() ? 1 : 0) +
        L" HUDSizeOffset=" + std::to_wstring(hudController_.SizeOffset()) +
        L" StartWithWindows=" + std::to_wstring(startWithWindows_ ? 1 : 0));
}

App::~App()
{
    Log(L"ClawHUD exiting");
    StopRuntimeSources();
    hudController_.DestroyPresentation();
    tray_.Destroy();
    runtimeMessageWindow_.Destroy();
    if (instanceMutex_)
    {
        ReleaseMutex(instanceMutex_);
        CloseHandle(instanceMutex_);
    }
}

void App::StopRuntimeSources()
{
    // Bridge first so a pipe worker waiting in Dispatch() is released with
    // ShuttingDown before we join the pipe worker (both run on this thread).
    runtimeControlBridge_.Stop();
    runtimeControlPipeServer_.Stop();
    CancelResumeRecovery();
    StopProductionSampling(clawhud::SamplingStopCause::AppShutdown, false);
    desktopTelemetry_.Shutdown();
    gameSession_.StopSources();
    if (debugObservation_)
        debugObservation_->Stop();
    if (clawhud::ShouldRegisterGlobalHudHotkey(launchMode_) &&
        hudHotkeyRegistered_ && runtimeMessageWindow_.Window())
        UnregisterHotKey(runtimeMessageWindow_.Window(), kHudToggleHotkeyId);
    hudHotkeyRegistered_ = false;
}

clawhud::GameSessionHooks App::MakeGameSessionHooks()
{
    clawhud::GameSessionHooks hooks;
    hooks.runtimeState = [this]
    {
        return clawhud::GameSessionRuntimeState{
            hudController_.Enabled(), suspended_, resumeRecoveryActive_};
    };
    hooks.onForegroundChanged = [this](HWND window, DWORD processId)
    {
        productionTelemetry_.OnForegroundProcessChanged(processId);
        ReconcileHudVisibility();
        if (debugObservation_)
            debugObservation_->OnForegroundChanged(window, processId);
    };
    hooks.reconcileHudVisibility = [this] { ReconcileHudVisibility(); };
    hooks.setInGameForegroundProcess = [this](DWORD pid)
        { productionTelemetry_.SetInGameForegroundProcess(pid); };
    hooks.clearInGameForegroundProcess = [this]
        { productionTelemetry_.ClearInGameForegroundProcess(); };
    hooks.stopFpsSampling = [this]
        { productionTelemetry_.StopFpsSampling(); };
    hooks.startProductionSampling = [this] { StartProductionSampling(); };
    return hooks;
}

int App::Run()
{
    const auto instanceResult = AcquireSingleInstance();
    if (instanceResult != clawhud::SingleInstanceResult::Acquired)
    {
        if (launchMode_ != clawhud::LaunchMode::Managed)
            return 0;
        return ReportManagedStartupFailure(
            *clawhud::ManagedStartupExitCodeForSingleInstanceResult(instanceResult));
    }
    if (clawhud::ShouldRunSelfUpdate(launchMode_))
        CheckForUpdates();
    else
        clawhud::RuntimeLogger::Log(clawhud::RuntimeLogLevel::Info,
            L"ClawHUD self-update skipped launchMode=Managed");
    const auto deviceSelection = DetectSupportedHudDevice();
    auto hardware = deviceSelection.status;
    if (hardware == HardwareSupport::Supported &&
        !clawhud::IsHudDeviceSupportedInLaunchMode(deviceSelection,
            launchMode_ == clawhud::LaunchMode::Managed))
        hardware = HardwareSupport::Unsupported;
    if (hardware == HardwareSupport::Supported &&
        !clawhud::IsHudDeviceSelectionAdmitted(deviceSelection))
    {
        clawhud::RuntimeLogger::Log(clawhud::RuntimeLogLevel::Error,
            L"Supported hardware decision did not include an admitted device model");
        hardware = HardwareSupport::Indeterminate;
    }
    if (hardware == HardwareSupport::Unsupported)
    {
        if (!clawhud::ShouldShowStartupFailureUi(launchMode_))
            return ReportManagedStartupFailure(
                clawhud::ManagedStartupExitCode::UnsupportedHardware);
        MessageBoxW(nullptr, L"This device is not supported by ClawHUD.", L"ClawHUD",
            MB_OK | MB_ICONWARNING);
        return 0;
    }
    if (hardware == HardwareSupport::Indeterminate)
    {
        if (!clawhud::ShouldShowStartupFailureUi(launchMode_))
            return ReportManagedStartupFailure(
                clawhud::ManagedStartupExitCode::HardwareIndeterminate);
        MessageBoxW(nullptr,
            L"This device could not be identified. ClawHUD will exit without making any changes.",
            L"ClawHUD", MB_OK | MB_ICONWARNING);
        return 0;
    }
    selectedHudDeviceModel_ = deviceSelection.model;
    const bool desktopTelemetry = selectedHudDeviceModel_->capabilities.telemetrySource ==
        clawhud::TelemetrySourcePolicy::DesktopLibre;
    hudController_.SetPresentationStatisticsDiagnosticPolicy(desktopTelemetry
        ? clawhud::HudPresentStatisticsDiagnosticPolicy::Desktop
        : clawhud::HudPresentStatisticsDiagnosticPolicy::LegacyClaw);
    if (!presentMonTelemetryProvider_.ConfigureExpectedGpuVendor(
            selectedHudDeviceModel_->capabilities.expectedGpuVendor))
    {
        clawhud::RuntimeLogger::Log(clawhud::RuntimeLogLevel::Error,
            L"PresentMon GPU vendor policy could not be configured before initialization");
        if (launchMode_ == clawhud::LaunchMode::Managed)
            return ReportManagedStartupFailure(
                clawhud::ManagedStartupExitCode::RuntimeInitializationFailed);
        return 1;
    }
    if (!productionTelemetry_.ConfigureDeviceSensors(
            selectedHudDeviceModel_->capabilities.sensors,
            selectedHudDeviceModel_->capabilities.msiEcFanLayout,
            selectedHudDeviceModel_->capabilities.msiEcBatteryCurrentEncoding,
            selectedHudDeviceModel_->capabilities.telemetrySource,
            selectedHudDeviceModel_->capabilities.batterySampling))
    {
        clawhud::RuntimeLogger::Log(clawhud::RuntimeLogLevel::Error,
            L"EC sensor policy could not be configured before sampling");
        if (launchMode_ == clawhud::LaunchMode::Managed)
            return ReportManagedStartupFailure(
                clawhud::ManagedStartupExitCode::RuntimeInitializationFailed);
        return 1;
    }
    const bool isA8Model = clawhud::A8TelemetryEvidence::IsEnabledForModel(
        selectedHudDeviceModel_->modelId);
    if (!productionTelemetry_.ConfigureA8TelemetryEvidence(isA8Model))
    {
        clawhud::RuntimeLogger::Log(clawhud::RuntimeLogLevel::Error,
            L"A8 telemetry evidence policy could not be configured before sampling");
        if (launchMode_ == clawhud::LaunchMode::Managed)
            return ReportManagedStartupFailure(
                clawhud::ManagedStartupExitCode::RuntimeInitializationFailed);
        return 1;
    }
    if (!productionTelemetry_.ConfigureA8AdlxPower(isA8Model))
    {
        clawhud::RuntimeLogger::Log(clawhud::RuntimeLogLevel::Error,
            L"A8 ADLX power policy could not be configured before sampling");
        if (launchMode_ == clawhud::LaunchMode::Managed)
            return ReportManagedStartupFailure(
                clawhud::ManagedStartupExitCode::RuntimeInitializationFailed);
        return 1;
    }
    // PresentMon shared-runtime prerequisite. Gated here so an unsupported device
    // or a losing second instance never reaches the elevated MSI path, and so a
    // fatal result stops startup before any runtime side effect below.
    if (const auto startupExitCode = HandlePresentMonRuntimeBootstrapResult(
            clawhud::EnsurePresentMonRuntime()))
        return *startupExitCode;
    // Managed launch is not the owner of the Standalone startup task and must
    // not create / delete / rewrite it; SetStartWithWindows over IPC is also
    // rejected at the semantic control boundary.
    if (clawhud::ShouldReconcileStartupRegistration(launchMode_))
    {
        if (!ApplyStartupRegistration())
            clawhud::RuntimeLogger::Log(clawhud::RuntimeLogLevel::Error,
                L"Startup registration failed");
    }
    else
    {
        clawhud::RuntimeLogger::Log(clawhud::RuntimeLogLevel::Info,
            L"Startup registration reconciliation skipped launchMode=Managed");
    }
    if (!runtimeMessageWindow_.Create(instance_))
    {
        if (launchMode_ == clawhud::LaunchMode::Managed)
            return ReportManagedStartupFailure(
                clawhud::ManagedStartupExitCode::RuntimeInitializationFailed);
        clawhud::RuntimeLogger::Log(clawhud::RuntimeLogLevel::Error,
            L"Runtime message window initialization failed");
        return 1;
    }
    // Standalone gets the system tray (and, through it, the legacy Settings
    // entry point). Managed has no shell surface; the runtime below is identical.
    if (launchMode_ == clawhud::LaunchMode::Standalone && !tray_.Create(instance_))
    {
        clawhud::RuntimeLogger::Log(clawhud::RuntimeLogLevel::Error,
            L"Tray initialization failed");
        return 1;
    }
    productionTelemetry_.Bind(runtimeMessageWindow_.Window(), [this] { RenderProductionHud(); });
    desktopTelemetry_.Bind(runtimeMessageWindow_.Window());
    gameSession_.BindMessageWindow(runtimeMessageWindow_.Window());
    if (!gameSession_.StartWindowSource())
    {
        clawhud::RuntimeLogger::Log(clawhud::RuntimeLogLevel::Warn,
            L"Production game window source failed to start; continuing with generic/Steam detection");
    }
    const bool steamWatcherStarted = gameSession_.StartSteamWatcher();
    if (!steamWatcherStarted)
        clawhud::RuntimeLogger::Log(clawhud::RuntimeLogLevel::Warn,
            L"Steam RunningAppID watcher initialization failed");
    gameSession_.InitializeSteamSession(steamWatcherStarted);
    if (debugLoggingEnabled_)
    {
        debugObservation_ = std::make_unique<clawhud::DebugObservationController>(
            presentMonTelemetryProvider_);
        debugObservation_->Start();
    }
    if (clawhud::ShouldRegisterGlobalHudHotkey(launchMode_))
    {
        hudHotkeyRegistered_ = RegisterHotKey(runtimeMessageWindow_.Window(),
            kHudToggleHotkeyId, MOD_NOREPEAT, VK_F8) != FALSE;
        if (!hudHotkeyRegistered_)
            clawhud::RuntimeLogger::Log(clawhud::RuntimeLogLevel::Warn,
                L"RegisterHotKey(F8) failed; continuing without the global HUD toggle");
    }
    const auto presentMonPolicy = clawhud::PresentMonInitializationPolicyFor(
        selectedHudDeviceModel_->capabilities.telemetrySource);
    const bool providerReady = presentMonTelemetryProvider_.Initialize(presentMonPolicy);
    productionTelemetry_.InitializeA8TelemetryEvidence();
    Log(L"[PresentMon] providerReady=" + std::to_wstring(providerReady) +
        L" processReady=" + std::to_wstring(
            presentMonTelemetryProvider_.ProcessReady()) +
        L" systemReady=" + std::to_wstring(
            presentMonTelemetryProvider_.SystemReady()) +
        L" systemTelemetryPolicy=" +
        (clawhud::ShouldInitializePresentMonSystemTelemetry(presentMonPolicy)
            ? L"full" : L"skipped-desktop"));
    if (!gameSession_.StartForegroundTracking())
    {
        if (launchMode_ == clawhud::LaunchMode::Managed)
            return ReportManagedStartupFailure(
                clawhud::ManagedStartupExitCode::RuntimeInitializationFailed);
        clawhud::RuntimeLogger::Log(clawhud::RuntimeLogLevel::Error,
            L"Foreground tracker initialization failed");
        return 1;
    }
    if (hudController_.Enabled())
    {
        if (!hudController_.Ensure())
        {
            hudController_.AbandonEnable();
            clawhud::RuntimeLogger::Log(clawhud::RuntimeLogLevel::Warn,
                L"Persisted HUD enable restore failed during initialization");
        }
        else
        {
            gameSession_.ReevaluateForeground();
            ReconcileHudVisibility();
        }
    }
    if (clawhud::SupportsIntelVrrFix(selectedHudDeviceModel_))
    {
        // Preserve the existing Start(false) behavior for admitted Intel models:
        // it intentionally records the disabled/retry result path.
        tweakStartupCoordinator_.Start(intelVrrRangeFixEnabled_);
    }
    else
    {
        clawhud::RuntimeLogger::Log(clawhud::RuntimeLogLevel::Info,
            L"Intel VRR startup work skipped: selected device has no Intel VRR Fix capability");
    }
    runtimeControlBridge_.Start(std::this_thread::get_id(),
        [this]
        {
            return PostMessageW(runtimeMessageWindow_.Window(),
                kRuntimeControlDispatchMessage, 0, 0) != FALSE;
        },
        [this](const clawhud::control::ControlRequest& request)
        {
            clawhud::RuntimeControlMetadata metadata;
            metadata.applicationVersion = CLAWHUD_VERSION_UTF8;
            metadata.launchMode = clawhud::ToWireLaunchMode(launchMode_);
            return clawhud::ExecuteRuntimeControlRequest(request, *this, metadata);
        });
    const bool controlPipeStarted = runtimeControlPipeServer_.Start(
            [this](const clawhud::control::ControlRequest& request)
            {
                return runtimeControlBridge_.Dispatch(request);
            },
            [this]
            {
                return PostMessageW(runtimeMessageWindow_.Window(),
                    kRuntimeControlShutdownReadyMessage, 0, 0) != FALSE;
            });
    if (!controlPipeStarted &&
        clawhud::ShouldFailStartupWhenControlIpcUnavailable(launchMode_))
        return ReportManagedStartupFailure(
            clawhud::ManagedStartupExitCode::ControlIpcUnavailable);
    if (!controlPipeStarted)
        clawhud::RuntimeLogger::Log(clawhud::RuntimeLogLevel::Error,
            L"Control pipe server did not start; continuing without external Control IPC");
    if (controlPipeStarted &&
        clawhud::ShouldInitializeFreshManagedSettings(launchMode_))
        hudSettingsStore_.CreateFreshDefaultsIfMissing();
    return ProcessMessages();
}

bool App::SetIntelVrrRangeFixEnabled(bool enabled)
{
    if (!clawhud::SupportsIntelVrrFix(selectedHudDeviceModel_))
        return false;

    // The startup coordinator reads this persisted policy on the next app start;
    // changing the toggle does not apply or restore display configuration immediately.
    intelVrrRangeFixEnabled_ = enabled;
    hudSettingsStore_.SaveIntelVrrRangeFixEnabled(enabled);
    return true;
}

std::optional<clawhud::IntelVrrRunResult> App::IntelVrrLastResult() const
{
    if (!clawhud::SupportsIntelVrrFix(selectedHudDeviceModel_))
        return std::nullopt;
    return clawhud::IntelVrrResultStore::Load();
}

std::optional<clawhud::RuntimeDeviceInfo> App::GetDeviceInfo() const
{
    if (!selectedHudDeviceModel_ || !selectedHudDeviceModel_->admittedToProduction ||
        selectedHudDeviceModel_->modelId.empty() || selectedHudDeviceModel_->familyId.empty() ||
        selectedHudDeviceModel_->displayName.empty())
        return std::nullopt;

    const auto& model = *selectedHudDeviceModel_;
    return clawhud::RuntimeDeviceInfo{
        std::string(model.modelId),
        std::string(model.familyId),
        std::string(model.displayName),
        model.capabilities.expectedGpuVendor,
        clawhud::SupportsIntelVrrFix(&model),
    };
}

clawhud::RuntimeSettingsSnapshot App::GetSettingsSnapshot() const
{
    clawhud::RuntimeSettingsSnapshot snapshot;
    snapshot.startWithWindows = startWithWindows_;
    snapshot.hudEnabled = hudController_.Enabled();
    snapshot.hudSizeOffset = hudController_.SizeOffset();
    snapshot.hudFont = hudController_.Font();
    snapshot.hudOptions = hudController_.Options();
    snapshot.intelVrrRangeFixEnabled =
        clawhud::SupportsIntelVrrFix(selectedHudDeviceModel_) && intelVrrRangeFixEnabled_;
    snapshot.intelVrrLastResult = IntelVrrLastResult();
    return snapshot;
}

bool App::PreviewHudOpacity(float opacity)
{
    return SetHudOpacity(opacity, false);
}

bool App::CommitHudOpacity(float opacity)
{
    return SetHudOpacity(opacity, true);
}

bool App::SetStartWithWindows(bool enabled)
{
    if (!clawhud::ShouldAllowStartWithWindowsMutation(launchMode_))
        return false;
    if (startWithWindows_ == enabled)
        return true;
    const bool previous = startWithWindows_;
    startWithWindows_ = enabled;
    if (!ApplyStartupRegistration())
    {
        startWithWindows_ = previous;
        clawhud::RuntimeLogger::Log(clawhud::RuntimeLogLevel::Warn,
            enabled ? L"Startup registration failed" : L"Startup task removal failed");
        return false;
    }
    SaveHudSettings();
    return true;
}

void App::HandleSystemSuspend()
{
    if (suspended_)
        return;
    suspended_ = true;
    CancelResumeRecovery();
    hudController_.HideForSuspend();
    PauseProductionSamplingForSuspend();
    gameSession_.DiscardPendingSuspendEvents();
    Log(L"System suspend detected");
}

void App::HandleSystemResume()
{
    if (!clawhud::ResumeRecoveryShouldStart(resumeRecoveryActive_))
        return;
    if (clawhud::ResumeRecoveryNeedsSuspendFallback(suspended_))
    {
        hudController_.HideForResumeFallback();
        PauseProductionSamplingForSuspend();
        gameSession_.DiscardPendingSuspendEvents();
        Log(L"Suspend notification was missed; resume fallback prepared");
    }
    suspended_ = false;
    resumeRecoveryActive_ = true;
    resumeRecoveryAttempts_ = 0;
    SetTimer(runtimeMessageWindow_.Window(), kResumeRecoveryTimerId,
        clawhud::kResumeRecoveryIntervalMs, nullptr);
    Log(L"System resume detected");
    Log(L"HUD resume recovery started");
}

void App::TryResumeRecovery()
{
    if (!resumeRecoveryActive_)
        return;

    ++resumeRecoveryAttempts_;
    // Re-evaluate the actual current foreground game now; never restore a
    // pre-suspend game just because it is still alive / was previously tracked.
    gameSession_.ReconcileForeground();
    gameSession_.ReevaluateForeground();
    const DWORD processId = gameSession_.CurrentForegroundGameProcessId();
    const bool processAlive = processId && ProcessAlive(processId);
    const bool retainVerifier = clawhud::ResumeRecoveryCanRetainVerifier(
        processId, gameSession_.VerifierProcessId(), gameSession_.VerifierRunning());
    const bool rendererForegroundActive = gameSession_.CurrentForegroundGameActive();
    const bool hudEnabled = hudController_.Enabled();
    const auto manualOverride = hudController_.ManualOverride();
    const auto visibilityMode = hudController_.VisibilityMode();
    const bool expectedVisible = hudEnabled &&
        (manualOverride.has_value()
            ? *manualOverride
            : visibilityMode == clawhud::HudVisibilityMode::Always ||
                rendererForegroundActive);
    const bool visibilityUsesForeground = !manualOverride.has_value() &&
        visibilityMode == clawhud::HudVisibilityMode::InGameOnly;
    gameSession_.DiscardPendingRenderVerifierEvents();
    if (clawhud::ResumeRecoveryShouldWaitForForeground(
        hudEnabled, visibilityUsesForeground, processAlive,
        rendererForegroundActive, resumeRecoveryAttempts_))
    {
        SetTimer(runtimeMessageWindow_.Window(), kResumeRecoveryTimerId,
            clawhud::kResumeRecoveryIntervalMs, nullptr);
        return;
    }

    bool freshFrameReady = !expectedVisible || hudController_.HasPresentation();
    if (expectedVisible && hudController_.HasPresentation())
    {
        const HRESULT clearHr = hudController_.RenderRecoveryFrame();
        freshFrameReady = clawhud::ResumeRecoveryFrameWasPresented(clearHr);
        if (!freshFrameReady && clearHr != S_FALSE && resumeRecoveryAttempts_ == 1)
            freshFrameReady = hudController_.Recreate(false);
    }
    if (!clawhud::ResumeRecoveryMayShowHud(expectedVisible, freshFrameReady))
    {
        resumeRecoveryActive_ = true;
        if (!clawhud::ResumeRecoveryHasAttemptsRemaining(resumeRecoveryAttempts_))
        {
            CancelResumeRecovery();
            clawhud::RuntimeLogger::Log(clawhud::RuntimeLogLevel::Warn,
                L"HUD resume recovery exhausted");
            return;
        }
        SetTimer(runtimeMessageWindow_.Window(), kResumeRecoveryTimerId,
            clawhud::kResumeRecoveryIntervalMs, nullptr);
        return;
    }

    resumeRecoveryActive_ = false;
    ReconcileHudVisibility();
    if (expectedVisible && !HudVisible() && resumeRecoveryAttempts_ == 1)
    {
        hudController_.Recreate(true);
        ReconcileHudVisibility();
    }

    const bool recovered = !expectedVisible || HudVisible();
    if (recovered)
    {
        if (retainVerifier && gameSession_.VerifierProcessId() == processId &&
            gameSession_.VerifierRunning())
            Log(L"[GameDetection] verifier.resume-retained pid=" +
                std::to_wstring(processId));
        else if (processAlive && gameSession_.VerifierProcessId() == processId &&
            gameSession_.VerifierRunning())
            Log(L"[GameDetection] verifier.resume-restarted pid=" +
                std::to_wstring(processId));
        const unsigned completedAttempt = resumeRecoveryAttempts_;
        CancelResumeRecovery();
        if (clawhud::ShouldReevaluateForegroundAfterResume(
            hudEnabled, recovered))
            gameSession_.ReevaluateForeground();
        Log(L"HUD resume recovery completed attempt=" +
            std::to_wstring(completedAttempt));
        return;
    }

    resumeRecoveryActive_ = true;
    if (!clawhud::ResumeRecoveryHasAttemptsRemaining(resumeRecoveryAttempts_))
    {
        CancelResumeRecovery();
        clawhud::RuntimeLogger::Log(clawhud::RuntimeLogLevel::Warn,
            L"HUD resume recovery exhausted");
        return;
    }
    SetTimer(runtimeMessageWindow_.Window(), kResumeRecoveryTimerId,
        clawhud::kResumeRecoveryIntervalMs, nullptr);
}

void App::StopHud()
{
    hudController_.MarkDisabled();
    StopProductionSampling(clawhud::SamplingStopCause::HudDisabled, true);
    gameSession_.ResetForegroundGameSession(L"hud-disabled");
    productionTelemetry_.StopFpsSampling();
    ReconcileHudVisibility();
    hudController_.ShutdownPresentation();
}

bool App::SetHudEnabled(bool enabled)
{
    if (!enabled)
    {
        StopHud();
        SaveHudEnabledSetting(false);
        return true;
    }
    if (!hudController_.Ensure()) return false;
    hudController_.MarkEnabled(true);
    gameSession_.ReevaluateForeground();
    hudController_.ResetManualOverride();
    ReconcileHudVisibility();
    SaveHudEnabledSetting(true);
    return true;
}

void App::SetHudAlignment(clawhud::HudAlignment alignment)
{
    if (hudController_.SetAlignment(alignment))
        SaveHudSettings();
}

void App::SetHudFont(clawhud::HudFont font)
{
    // The Settings frontend refreshes its own controls from the authoritative
    // snapshot after this call (including the SetFont-failed path), so the
    // runtime setter no longer reaches back into the Win32 window.
    if (hudController_.SetFont(font))
        SaveHudSettings();
}

void App::SetHudBackgroundMode(clawhud::HudBackgroundMode mode)
{
    if (hudController_.SetBackgroundMode(mode))
        SaveHudSettings();
}

bool App::SetHudOpacity(float opacity, bool persist)
{
    if (!hudController_.SetOpacity(opacity))
        return false;
    if (persist) SaveHudSettings();
    return true;
}

void App::SetHudSizeOffset(int offset)
{
    if (hudController_.SetSizeOffset(offset))
        SaveHudSettings();
}

void App::RenderProductionHud(bool allowHidden)
{
    clawhud::HudTelemetrySnapshot snapshot{};
    productionTelemetry_.FillSnapshot(snapshot);
    if (selectedHudDeviceModel_ &&
        selectedHudDeviceModel_->capabilities.telemetrySource ==
            clawhud::TelemetrySourcePolicy::DesktopLibre)
    {
        hudController_.Render(clawhud::FormatDesktopHud(
            desktopTelemetry_.Snapshot(), snapshot.presentMonDisplayedFps), allowHidden);
        return;
    }
    snapshot.showUnavailableMetrics = selectedHudDeviceModel_ &&
        selectedHudDeviceModel_->modelId == "msi.claw.bz2em";
    hudController_.Render(snapshot, allowHidden);
}

void App::HandleTimer(UINT_PTR timerId)
{
    // EC / battery / FPS samples share the same HUD/suspend guard; the graphics
    // API retry deliberately has none; the resume timer drives recovery.
    const bool hudSampleAllowed =
        !suspended_ && hudController_.Enabled() && HudVisible();
    switch (timerId)
    {
    case clawhud::kEcHudTimerId:
        if (hudSampleAllowed)
            productionTelemetry_.SampleSystemEc();
        break;
    case clawhud::kBatteryHudTimerId:
        if (hudSampleAllowed)
            productionTelemetry_.SampleBattery();
        break;
    case clawhud::kPresentMonFpsTimerId:
        if (hudSampleAllowed)
            productionTelemetry_.SampleFps();
        break;
    case kResumeRecoveryTimerId:
        TryResumeRecovery();
        break;
    default:
        break;
    }
}

void App::StartProductionSampling()
{
    if (suspended_ || !HudVisible())
        return;
    productionTelemetry_.StartBaseSampling();
    if (selectedHudDeviceModel_ &&
        selectedHudDeviceModel_->capabilities.telemetrySource ==
            clawhud::TelemetrySourcePolicy::DesktopLibre)
        desktopTelemetry_.Start();
    gameSession_.EnsureRenderVerification();
    productionTelemetry_.StartFpsSampling();
}

void App::PauseProductionSamplingForSuspend()
{
    desktopTelemetry_.Pause();
    productionTelemetry_.StopSamplingTimersAndFps();
    gameSession_.StopRenderVerification(L"suspend", false);
    // Suspend is a transient gate: preserve the elevated EC helper so resume does
    // not re-prompt for UAC. If the OS invalidated the pipe across sleep, the
    // first post-resume read fails once and stays launch-suppressed.
    productionTelemetry_.ResetSamplingState(
        clawhud::SamplingStopCauseReason(clawhud::SamplingStopCause::Suspend));
}

void App::CancelResumeRecovery()
{
    KillTimer(runtimeMessageWindow_.Window(), kResumeRecoveryTimerId);
    resumeRecoveryActive_ = false;
    resumeRecoveryAttempts_ = 0;
}

void App::StopProductionSampling(clawhud::SamplingStopCause cause,
    bool stopRenderVerification)
{
    desktopTelemetry_.Pause();
    productionTelemetry_.StopSamplingTimersAndFps();
    if (stopRenderVerification)
        gameSession_.StopRenderVerification();
    productionTelemetry_.ResetSamplingState(clawhud::SamplingStopCauseReason(cause));
    if (clawhud::EcHelperLifetimeForStop(cause) == clawhud::EcHelperLifetime::Release)
    {
        productionTelemetry_.ReleaseEcHelper();
        productionTelemetry_.ReleaseA8AdlxPower();
    }
}

void App::HandleDesktopLibreTelemetryReady()
{
    desktopTelemetry_.AcknowledgeNotification();
    if (!selectedHudDeviceModel_ ||
        selectedHudDeviceModel_->capabilities.telemetrySource !=
            clawhud::TelemetrySourcePolicy::DesktopLibre ||
        !desktopTelemetry_.Active() || !hudController_.Enabled() || !HudVisible() ||
        suspended_ || resumeRecoveryActive_ || exiting_)
        return;
    RenderProductionHud();
}

void App::SetHudVisibilityMode(clawhud::HudVisibilityMode mode)
{
    const auto previousMode = hudController_.SetVisibilityMode(mode);
    if (mode != previousMode)
    {
        DWORD foregroundProcessId{};
        if (mode == clawhud::HudVisibilityMode::Always)
        {
            // Adopt the currently known foreground PID immediately instead of
            // waiting for the next foreground-change event.
            HWND foreground = GetForegroundWindow();
            if (foreground)
                GetWindowThreadProcessId(foreground, &foregroundProcessId);
        }
        productionTelemetry_.SetVisibilityMode(mode, foregroundProcessId);
        if (mode == clawhud::HudVisibilityMode::InGameOnly)
        {
            // Evaluate the current foreground screen now instead of waiting for
            // the next WinEvent: an already-known admitted game becomes the
            // In-Game Only target immediately.
            gameSession_.ReevaluateForeground();
        }
        if (!suspended_ && hudController_.Enabled() && HudVisible())
            productionTelemetry_.SampleFps();
    }
    SaveHudSettings();
    ReconcileHudVisibility();
}

void App::HandleHudToggleHotkey()
{
    const auto hotkeyOverride = clawhud::ResolveHudHotkeyOverride(
        hudController_.Enabled(), HudVisible());
    if (!hotkeyOverride.has_value())
    {
        clawhud::RuntimeLogger::Log(clawhud::RuntimeLogLevel::Debug,
            L"F8 HUD override ignored: HUD disabled");
        return;
    }
    clawhud::RuntimeLogger::Log(clawhud::RuntimeLogLevel::Info,
        *hotkeyOverride ? L"F8 HUD override=show" : L"F8 HUD override=hide");
    hudController_.SetManualOverride(*hotkeyOverride);
    ReconcileHudVisibility();
}

void App::ReconcileHudVisibility()
{
    if (!hudController_.HasPresentation())
        return;
    if (suspended_ || resumeRecoveryActive_)
    {
        hudController_.HideForLifecycleGate();
        return;
    }
    gameSession_.RevalidateCurrentForegroundGame();
    const bool foregroundGameActive = gameSession_.CurrentForegroundGameActive();
    const auto effects = hudController_.ReconcileVisibility(foregroundGameActive);
    if (effects.startProductionSampling)
        StartProductionSampling();
    if (effects.stopProductionSampling)
        StopProductionSampling(clawhud::SamplingStopCause::HudHidden, false);
}

clawhud::SingleInstanceResult App::AcquireSingleInstance()
{
    instanceMutex_ = CreateMutexW(nullptr, TRUE, kInstanceMutexName);
    if (!instanceMutex_)
    {
        clawhud::RuntimeLogger::Log(clawhud::RuntimeLogLevel::Error,
            L"CreateMutex failed; exiting");
        return clawhud::SingleInstanceResult::Failed;
    }
    if (GetLastError() == ERROR_ALREADY_EXISTS)
    {
        Log(L"another ClawHUD instance already exists");
        CloseHandle(instanceMutex_);
        instanceMutex_ = nullptr;
        return clawhud::SingleInstanceResult::AlreadyRunning;
    }
    return clawhud::SingleInstanceResult::Acquired;
}

void App::LoadHudSettings()
{
    const auto settings = hudSettingsStore_.Load();
    debugLoggingEnabled_ = settings.debugLoggingEnabled;
    startWithWindows_ = settings.startWithWindows;
    intelVrrRangeFixEnabled_ = settings.intelVrrRangeFixEnabled;
    clawhud::HudControllerState hudState;
    hudState.enabled = settings.hudEnabled;
    hudState.options.alignment = settings.alignment;
    hudState.font = settings.font;
    hudState.options.backgroundMode = settings.backgroundMode;
    hudState.options.visibilityMode = settings.visibilityMode;
    hudState.sizeOffset = settings.sizeOffset;
    hudState.options.backgroundOpacity = settings.backgroundOpacity;
    hudController_.RestoreState(hudState);
}

void App::SaveHudSettings() const
{
    const auto& options = hudController_.Options();
    clawhud::HudSettings settings;
    settings.alignment = options.alignment;
    settings.font = hudController_.Font();
    settings.backgroundMode = options.backgroundMode;
    settings.visibilityMode = options.visibilityMode;
    settings.backgroundOpacity = options.backgroundOpacity;
    settings.sizeOffset = hudController_.SizeOffset();
    settings.startWithWindows = startWithWindows_;
    hudSettingsStore_.Save(settings);
}

void App::SaveHudEnabledSetting(bool enabled) const
{
    hudSettingsStore_.SaveEnabled(enabled);
}

bool App::ApplyStartupRegistration() const
{
    // Reads the owned Task Scheduler "ClawHUD" logon task first and only
    // elevates (one bounded self-elevated child, verified by independent
    // readback) when it does not already match startWithWindows_. Targets the
    // stable VeloPack root execution stub when installed, so the task
    // survives `current` replacement across updates; portable/dev layouts
    // fall back to the running executable. Never --managed: Start-with-Windows
    // is a Standalone preference.
    const auto result = clawhud::SynchronizeStartupTask(startWithWindows_, executablePath_);
    clawhud::RuntimeLogger::Log(clawhud::RuntimeLogLevel::Debug,
        L"Startup task synchronize: " + result.message);
    return result.success;
}

void App::CheckForUpdates()
{
    try
    {
        // Bounded custom source: the pinned VeloPack 1.2.158 GithubSource has no
        // request timeout, so a stalled endpoint could block startup forever.
        // VeloPack still owns version comparison, delta selection, staging, and
        // package validation.
        Velopack::UpdateManager manager(std::make_unique<clawhud::ClawHudUpdateSource>());
        // Standalone lets Velopack restart ClawHUD normally; Managed applies and
        // exits so the external owner relaunches `ClawHUD.exe --managed` itself.
        // Both update sources use this one decision.
        const bool restart = clawhud::ShouldRestartAfterVelopackUpdate(launchMode_);
        const std::wstring modeLog = std::wstring(L" launchMode=") +
            clawhud::LaunchModeName(launchMode_) + L" restart=" +
            (restart ? L"1" : L"0");
        const auto pending = manager.UpdatePendingRestart();
        if (pending.has_value())
        {
            Log(L"Velopack: applying pending update silently" + modeLog);
            manager.WaitExitThenApplyUpdates(*pending, true, restart);
            std::exit(0);
        }
        const auto update = manager.CheckForUpdates();
        if (!update.has_value())
        {
            Log(L"Velopack: no update available");
            return;
        }
        Log(L"Velopack: downloaded update apply silently" + modeLog);
        manager.DownloadUpdates(*update);
        manager.WaitExitThenApplyUpdates(*update, true, restart);
        std::exit(0);
    }
    catch (const std::exception&)
    {
        // Bounded failure: offline / DNS / TLS / stalled endpoint / oversized
        // feed all land here. Network update availability is not a prerequisite.
        Log(L"Velopack: update source unavailable; continuing installed version");
    }
}

std::optional<int> App::HandlePresentMonRuntimeBootstrapResult(
    clawhud::PresentMonRuntimeBootstrapResult result)
{
    using clawhud::PresentMonRuntimeStartupAction;
    const auto action = clawhud::PresentMonRuntimeStartupActionForResult(result);
    if (action == PresentMonRuntimeStartupAction::Continue)
        return std::nullopt;

    if (!clawhud::ShouldShowStartupFailureUi(launchMode_))
    {
        const auto exitCode = clawhud::ManagedPresentMonStartupExitCodeForResult(result);
        return ReportManagedStartupFailure(
            exitCode.value_or(clawhud::ManagedStartupExitCode::PresentMonInstallFailed));
    }

    clawhud::RuntimeLogger::Log(clawhud::RuntimeLogLevel::Error,
        std::wstring(L"PresentMon runtime prerequisite failed result=") +
        clawhud::PresentMonRuntimeBootstrapResultName(result));

    const wchar_t* message = nullptr;
    switch (result)
    {
    case clawhud::PresentMonRuntimeBootstrapResult::InstalledRebootRequired:
        message = L"ClawHUD installed the required PresentMon runtime, but Windows "
            L"reports that a restart is required before it can be used.\n\n"
            L"Restart Windows, then launch ClawHUD again.";
        break;
    case clawhud::PresentMonRuntimeBootstrapResult::ElevationCancelled:
        message = L"ClawHUD requires the PresentMon runtime for HUD telemetry.\n\n"
            L"Installation was cancelled, so ClawHUD will exit without starting "
            L"the HUD.";
        break;
    case clawhud::PresentMonRuntimeBootstrapResult::MsiMissing:
        message = L"The required PresentMon runtime installer is missing from this "
            L"ClawHUD installation.\n\nReinstall or update ClawHUD.";
        break;
    case clawhud::PresentMonRuntimeBootstrapResult::InstallTimedOut:
        message = L"PresentMon runtime installation is taking longer than expected. "
            L"ClawHUD will exit, but Windows Installer has not been stopped.\n\n"
            L"Launch ClawHUD again once the installation finishes.";
        break;
    default:
        message = L"ClawHUD could not prepare the required PresentMon runtime.\n\n"
            L"ClawHUD will exit without starting the HUD.";
        break;
    }
    const UINT icon = action == PresentMonRuntimeStartupAction::ExitInformational
        ? MB_ICONWARNING
        : MB_ICONERROR;
    MessageBoxW(nullptr, message, L"ClawHUD", MB_OK | icon);
    return 0;
}

void App::OpenSettings()
{
    if (launchMode_ != clawhud::LaunchMode::Standalone)
    {
        // Managed mode has no standalone shell; guard here too so a future
        // accidental internal call cannot launch the frontend.
        clawhud::RuntimeLogger::Log(clawhud::RuntimeLogLevel::Debug,
            L"OpenSettings ignored in Managed mode");
        return;
    }
    // The WPF frontend is a separate process bound to this exact runtime PID;
    // it owns its own session-scoped single-instance / bring-to-front behaviour.
    clawhud::LaunchSettingsFrontend(executablePath_, GetCurrentProcessId());
}

void App::HandleRuntimeControlDispatch()
{
    runtimeControlBridge_.DrainOnMainThread();
}

void App::HandleRuntimeControlShutdownReady()
{
    // The IPC RequestShutdown response was already delivered on the pipe
    // worker; enter the normal idempotent shutdown path.
    Exit();
}

void App::Exit()
{
    if (exiting_) return;
    exiting_ = true;
    StopRuntimeSources();
    tray_.Destroy();
    runtimeMessageWindow_.Destroy();
    PostQuitMessage(0);
}

int App::ProcessMessages()
{
    MSG message{};
    while (GetMessageW(&message, nullptr, 0, 0) > 0)
    {
        if (gameSession_.HandleMessage(message))
            continue;
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    return 0;
}
