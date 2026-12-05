#include "PresentMonRuntimeBootstrap.h"

#include "PresentMonApi2Api.h"
#include "PresentMonApi2Client.h"
#include "PresentMonRuntimeVersion.h"
#include "RuntimeLogger.h"

#include <shellapi.h>
#include <windows.h>

#include <filesystem>
#include <chrono>
#include <string>
#include <thread>
#include <vector>

#pragma comment(lib, "version.lib")

namespace clawhud
{
namespace
{
using GetVersion = PM_STATUS(__cdecl*)(PM_VERSION*);

void Log(const std::wstring& message) noexcept
{
    RuntimeLogger::Log(RuntimeLogLevel::Info,
        L"[PresentMonRuntime] " + message);
}

std::wstring Widen(const char* value)
{
    if (!value) return L"";
    return std::wstring(value, value + std::char_traits<char>::length(value));
}

std::wstring StatusText(PM_STATUS status)
{
    return std::to_wstring(static_cast<int>(status)) + L" (" +
        Widen(PresentMonApi2StatusName(status)) + L")";
}

std::filesystem::path ModulePath()
{
    wchar_t path[MAX_PATH]{};
    const DWORD chars = GetModuleFileNameW(nullptr, path, ARRAYSIZE(path));
    if (chars == 0 || chars >= ARRAYSIZE(path)) return {};
    return path;
}

std::wstring RegistryMiddlewarePath()
{
    HKEY key{};
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE,
        L"SOFTWARE\\INTEL\\PresentMon\\Service", 0,
        KEY_READ | KEY_WOW64_64KEY, &key) != ERROR_SUCCESS)
        return {};
    wchar_t value[1024]{};
    DWORD size = sizeof(value);
    DWORD type{};
    const auto result = RegQueryValueExW(key, L"sharedMiddlewarePath", nullptr,
        &type, reinterpret_cast<BYTE*>(value), &size);
    RegCloseKey(key);
    return result == ERROR_SUCCESS && type == REG_SZ ? value : L"";
}

struct ServiceSnapshot
{
    DWORD state{};
    DWORD processId{};
    bool present{};
};

ServiceSnapshot QueryService()
{
    SC_HANDLE manager = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
    if (!manager) return {};
    SC_HANDLE service = OpenServiceW(manager, L"PresentMonSharedService",
        SERVICE_QUERY_STATUS);
    if (!service)
    {
        CloseServiceHandle(manager);
        return {};
    }
    SERVICE_STATUS_PROCESS status{};
    DWORD size{};
    const bool queried = QueryServiceStatusEx(service, SC_STATUS_PROCESS_INFO,
        reinterpret_cast<BYTE*>(&status), sizeof(status), &size) != FALSE;
    CloseServiceHandle(service);
    CloseServiceHandle(manager);
    return queried ? ServiceSnapshot{ status.dwCurrentState, status.dwProcessId, true } :
        ServiceSnapshot{};
}

bool MiddlewareCompatible(const std::filesystem::path& path, bool logFailure)
{
    HMODULE middleware = LoadLibraryExW(path.c_str(), nullptr,
        LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
    if (!middleware)
    {
        if (logFailure)
            Log(L"staticMiddleware=load-failed path=" + path.wstring() +
                L" win32=" + std::to_wstring(GetLastError()));
        return false;
    }
    const auto getVersion = reinterpret_cast<GetVersion>(
        GetProcAddress(middleware, "pmGetApiVersion"));
    PM_VERSION version{};
    const PM_STATUS status = getVersion ? getVersion(&version) : PM_STATUS_FAILURE;
    const bool compatible = status == PM_STATUS_SUCCESS &&
        version.major == PM_API_VERSION_MAJOR && version.minor == PM_API_VERSION_MINOR;
    if (logFailure && (!getVersion || status != PM_STATUS_SUCCESS || !compatible))
        Log(L"staticMiddleware=api-incompatible path=" + path.wstring() +
            L" endpoint=" + (getVersion ? L"pmGetApiVersion" : L"missing") +
            L" status=" + StatusText(status) + L" api=" +
            std::to_wstring(version.major) + L"." + std::to_wstring(version.minor));
    FreeLibrary(middleware);
    return compatible;
}

PresentMonRuntimeReadinessEvidence ReadinessEvidence(bool logEvidence = true)
{
    const auto service = QueryService();
    const auto registryPath = RegistryMiddlewarePath();
    const std::filesystem::path middleware(registryPath);
    const bool middlewarePresent = !middleware.empty() &&
        std::filesystem::exists(middleware);

    bool versionFloorMet = false;
    if (middlewarePresent)
    {
        const auto installed = ReadRuntimeVersionResource(middleware);
        const auto required = RequiredPresentMonRuntimeVersion();
        versionFloorMet = installed &&
            RuntimeVersionAtLeast(*installed, required);
        if (logEvidence) Log(L"installedVersion=" +
            (installed
                ? std::to_wstring(installed->major) + L"." +
                    std::to_wstring(installed->minor) + L"." +
                    std::to_wstring(installed->patch)
                : std::wstring(L"unknown")) +
            L" requiredVersion=" + std::to_wstring(required.major) + L"." +
            std::to_wstring(required.minor) + L"." +
            std::to_wstring(required.patch) +
            L" action=" + (versionFloorMet ? L"reuse" : L"upgrade"));
    }

    PresentMonRuntimeReadinessEvidence evidence{
        service.state == SERVICE_RUNNING,
        !registryPath.empty(),
        middlewarePresent,
        !middleware.empty() && middleware.filename() == L"PresentMonAPI2.dll",
        !middleware.empty() && MiddlewareCompatible(middleware, logEvidence),
        versionFloorMet,
        service.present,
        service.state == SERVICE_START_PENDING,
    };
    if (logEvidence) Log(L"serviceState=" + std::to_wstring(service.state) +
        L" servicePid=" + std::to_wstring(service.processId) +
        L" middlewarePath=" + (registryPath.empty() ? L"<missing>" : registryPath) +
        L" middlewareExists=" + std::to_wstring(middlewarePresent ? 1 : 0) +
        L" middlewareNameValid=" + std::to_wstring(evidence.middlewareNameValid ? 1 : 0) +
        L" apiCompatible=" + std::to_wstring(evidence.compatible ? 1 : 0) +
        L" versionFloorMet=" + std::to_wstring(versionFloorMet ? 1 : 0));
    return evidence;
}

std::wstring ProbeFailureName(PresentMonApi2ProbeFailure failure)
{
    switch (failure)
    {
    case PresentMonApi2ProbeFailure::None: return L"none";
    case PresentMonApi2ProbeFailure::Initialize: return L"loader-initialize";
    case PresentMonApi2ProbeFailure::OpenSession: return L"pmOpenSession";
    case PresentMonApi2ProbeFailure::NullSession: return L"pmOpenSession-null-session";
    case PresentMonApi2ProbeFailure::GetIntrospectionRoot: return L"pmGetIntrospectionRoot";
    case PresentMonApi2ProbeFailure::NullIntrospectionRoot: return L"pmGetIntrospectionRoot-null-root";
    case PresentMonApi2ProbeFailure::FreeIntrospectionRoot: return L"pmFreeIntrospectionRoot";
    }
    return L"unknown";
}

void LogProbeFailure(const PresentMonApi2ProbeResult& probe) noexcept
{
    if (probe.failure == PresentMonApi2ProbeFailure::Initialize)
    {
        const auto& init = probe.initStatus;
        std::wstring message = L"liveProbe=failed stage=loader failure=" +
            Widen(PresentMonApi2InitFailureName(init.failure)) +
            L" loaderPath=" + (probe.loaderPath.empty()
                ? L"<missing>" : probe.loaderPath.wstring()) +
            L" win32=" + std::to_wstring(init.win32Error);
        if (init.failure == PresentMonApi2InitFailure::VersionQueryFailed)
            message += L" versionStatus=" + StatusText(init.apiStatus);
        if (init.missingEndpoint)
            message += L" missingEndpoint=" + Widen(init.missingEndpoint);
        Log(message);
        return;
    }

    std::wstring message = L"liveProbe=failed stage=" + ProbeFailureName(probe.failure);
    if (probe.failure == PresentMonApi2ProbeFailure::OpenSession ||
        probe.failure == PresentMonApi2ProbeFailure::NullSession)
        message += L" pmOpenSession=" + StatusText(probe.openSessionStatus) +
            L" session=" + (probe.sessionReturned ? L"non-null" : L"null");
    if (probe.introspectionRootReturned ||
        probe.failure == PresentMonApi2ProbeFailure::GetIntrospectionRoot ||
        probe.failure == PresentMonApi2ProbeFailure::NullIntrospectionRoot)
        message += L" pmGetIntrospectionRoot=" + StatusText(probe.introspectionStatus) +
            L" root=" + (probe.introspectionRootReturned ? L"non-null" : L"null");
    if (probe.introspectionRootReturned)
        message += L" pmFreeIntrospectionRoot=" + StatusText(probe.freeIntrospectionStatus);
    Log(message);
}

PresentMonApi2ProbeResult ProbeLiveReadiness() noexcept
{
    PresentMonApi2Client client;
    return ProbePresentMonApi2Session(client);
}

bool IsTransientLiveProbeFailure(const PresentMonApi2ProbeResult& probe) noexcept
{
    switch (probe.failure)
    {
    case PresentMonApi2ProbeFailure::Initialize:
        return probe.initStatus.failure == PresentMonApi2InitFailure::VersionQueryFailed &&
            IsTransientPresentMonRuntimeProbeStatus(probe.initStatus.apiStatus);
    case PresentMonApi2ProbeFailure::OpenSession:
        return IsTransientPresentMonRuntimeProbeStatus(probe.openSessionStatus);
    case PresentMonApi2ProbeFailure::GetIntrospectionRoot:
        return IsTransientPresentMonRuntimeProbeStatus(probe.introspectionStatus);
    default:
        return false;
    }
}

bool WaitForInstalledReadiness(PresentMonApi2ProbeResult& lastProbe,
    PresentMonRuntimeReadinessEvidence& lastEvidence,
    bool probeAlreadyAttempted) noexcept
{
    constexpr auto timeout = std::chrono::seconds(10);
    constexpr auto interval = std::chrono::milliseconds(250);
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    do
    {
        lastEvidence = ReadinessEvidence(false);
        if (!IsPresentMonRuntimePayloadCompatible(lastEvidence) ||
            !lastEvidence.servicePresent)
        {
            Log(L"validation=failed reason=installed-runtime-incompatible startup=abort");
            return false;
        }

        if (lastEvidence.serviceStartPending)
        {
            if (std::chrono::steady_clock::now() >= deadline)
            {
                Log(L"liveProbe=timeout serviceState=START_PENDING startup=abort");
                return false;
            }
            std::this_thread::sleep_for(interval);
            continue;
        }
        if (!lastEvidence.serviceRunning)
        {
            Log(L"validation=failed reason=service-not-running startup=abort");
            return false;
        }

        if (!probeAlreadyAttempted)
            lastProbe = ProbeLiveReadiness();
        probeAlreadyAttempted = false;
        if (lastProbe.failure == PresentMonApi2ProbeFailure::None)
            return true;
        if (!IsTransientLiveProbeFailure(lastProbe))
        {
            return false;
        }
        if (std::chrono::steady_clock::now() >= deadline)
            break;
        std::this_thread::sleep_for(interval);
    } while (true);
    Log(L"liveProbe=timeout reason=transient-pipe-error startup=abort");
    return false;
}

// How the elevated msiexec launch resolved. ElevationFailed carries the
// ShellExecuteExW error in launchError (ERROR_CANCELLED == user declined UAC).
enum class InstallerLaunch
{
    Completed,
    ElevationFailed,
    TimedOut,
    WaitFailed,
};

constexpr DWORD kInstallerWaitMs = 5 * 60 * 1000;

InstallerLaunch RunInstaller(const std::filesystem::path& msi, DWORD& exitCode,
    DWORD& launchError) noexcept
{
    std::wstring arguments = L"/i \"" + msi.wstring() + L"\" /qn /norestart";
    SHELLEXECUTEINFOW info{};
    info.cbSize = sizeof(info);
    info.fMask = SEE_MASK_NOCLOSEPROCESS;
    info.lpVerb = L"runas";
    info.lpFile = L"msiexec.exe";
    info.lpParameters = arguments.c_str();
    info.nShow = SW_HIDE;
    if (!ShellExecuteExW(&info))
    {
        launchError = GetLastError();
        return InstallerLaunch::ElevationFailed;
    }

    switch (ClassifyInstallerWait(
        WaitForSingleObject(info.hProcess, kInstallerWaitMs)))
    {
    case InstallerWaitOutcome::TimedOut:
        // ClawHUD's wait budget expired. Release only ClawHUD's handle and leave
        // the in-flight Windows Installer transaction alone -- no TerminateProcess.
        CloseHandle(info.hProcess);
        return InstallerLaunch::TimedOut;
    case InstallerWaitOutcome::Failed:
        CloseHandle(info.hProcess);
        return InstallerLaunch::WaitFailed;
    case InstallerWaitOutcome::Completed:
        break;
    }
    const bool read = GetExitCodeProcess(info.hProcess, &exitCode) != FALSE;
    CloseHandle(info.hProcess);
    return read ? InstallerLaunch::Completed : InstallerLaunch::WaitFailed;
}
}

std::filesystem::path PresentMonRuntimeMsiPathForModule(
    const std::filesystem::path& modulePath)
{
    if (modulePath.empty()) return {};
    return modulePath.parent_path() / L"runtime" /
        L"ClawHUD.PresentMonRuntime.msi";
}

RuntimeVersion RequiredPresentMonRuntimeVersion() noexcept
{
    return RuntimeVersion{
        static_cast<std::uint16_t>(CLAWHUD_PRESENTMON_RUNTIME_VERSION_MAJOR),
        static_cast<std::uint16_t>(CLAWHUD_PRESENTMON_RUNTIME_VERSION_MINOR),
        static_cast<std::uint16_t>(CLAWHUD_PRESENTMON_RUNTIME_VERSION_PATCH)};
}

std::optional<RuntimeVersion> ReadRuntimeVersionResource(
    const std::filesystem::path& binary) noexcept
{
    try
    {
        DWORD ignored{};
        const DWORD size = GetFileVersionInfoSizeW(binary.c_str(), &ignored);
        if (size == 0) return std::nullopt;
        std::vector<std::byte> data(size);
        if (!GetFileVersionInfoW(binary.c_str(), 0, size, data.data()))
            return std::nullopt;
        VS_FIXEDFILEINFO* fixed{};
        UINT fixedLength{};
        if (!VerQueryValueW(data.data(), L"\\",
                reinterpret_cast<LPVOID*>(&fixed), &fixedLength) ||
            !fixed || fixed->dwSignature != 0xFEEF04BD)
            return std::nullopt;
        return RuntimeVersion{
            static_cast<std::uint16_t>(HIWORD(fixed->dwFileVersionMS)),
            static_cast<std::uint16_t>(LOWORD(fixed->dwFileVersionMS)),
            static_cast<std::uint16_t>(HIWORD(fixed->dwFileVersionLS))};
    }
    catch (...)
    {
        return std::nullopt;
    }
}

bool IsPresentMonRuntimeReady() noexcept
{
    try
    {
        return IsPresentMonRuntimeInstallationCompatible(ReadinessEvidence()) &&
            ProbeLiveReadiness().failure == PresentMonApi2ProbeFailure::None;
    }
    catch (...) { return false; }
}

PresentMonRuntimeMsiExit ClassifyPresentMonRuntimeMsiExit(
    DWORD exitCode) noexcept
{
    if (exitCode == ERROR_SUCCESS)
        return PresentMonRuntimeMsiExit::SuccessCandidate;
    if (exitCode == ERROR_SUCCESS_REBOOT_REQUIRED)
        return PresentMonRuntimeMsiExit::RebootRequiredCandidate;
    return PresentMonRuntimeMsiExit::Failed;
}

PresentMonRuntimeBootstrapResult EnsurePresentMonRuntime() noexcept
{
    try
    {
        const auto evidence = ReadinessEvidence();
        PresentMonApi2ProbeResult liveProbe{};
        const bool shouldProbeNow = IsPresentMonRuntimeInstallationCompatible(evidence);
        const bool liveReady = shouldProbeNow &&
            ((liveProbe = ProbeLiveReadiness()).failure == PresentMonApi2ProbeFailure::None);
        const bool transientFailure = shouldProbeNow && !liveReady &&
            IsTransientLiveProbeFailure(liveProbe);
        switch (ClassifyPresentMonRuntimeReadiness(evidence, liveReady, transientFailure))
        {
        case PresentMonRuntimeReadinessAction::Ready:
            Log(L"state=ready action=none");
            return PresentMonRuntimeBootstrapResult::AlreadyReady;
        case PresentMonRuntimeReadinessAction::WaitForReadiness:
        {
            auto lastEvidence = evidence;
            if (WaitForInstalledReadiness(liveProbe, lastEvidence, shouldProbeNow) &&
                ClassifyPostInstallReadiness(lastEvidence, true) ==
                    PresentMonRuntimePostInstallReadiness::Installed)
            {
                Log(L"state=ready action=none reason=service-startup-wait");
                return PresentMonRuntimeBootstrapResult::AlreadyReady;
            }
            if (liveProbe.failure != PresentMonApi2ProbeFailure::None)
                LogProbeFailure(liveProbe);
            Log(L"state=validation-failed reason=live-session action=no-reinstall");
            return PresentMonRuntimeBootstrapResult::ValidationFailed;
        }
        case PresentMonRuntimeReadinessAction::FailWithoutInstall:
            LogProbeFailure(liveProbe);
            Log(L"state=validation-failed reason=live-session action=no-reinstall");
            return PresentMonRuntimeBootstrapResult::ValidationFailed;
        case PresentMonRuntimeReadinessAction::Install:
            break;
        }
        Log(L"state=install-required action=install");
        const auto msi = PresentMonRuntimeMsiPathForModule(ModulePath());
        Log(L"msi=" + msi.wstring());
        if (msi.empty() || !std::filesystem::exists(msi))
        {
            Log(L"validation=failed reason=msi_missing");
            return PresentMonRuntimeBootstrapResult::MsiMissing;
        }

        Log(L"elevation=requested");
        DWORD exitCode{};
        DWORD launchError{};
        switch (RunInstaller(msi, exitCode, launchError))
        {
        case InstallerLaunch::ElevationFailed:
            if (launchError == ERROR_CANCELLED)
            {
                Log(L"elevation=cancelled startup=abort");
                return PresentMonRuntimeBootstrapResult::ElevationCancelled;
            }
            Log(L"elevation=failed error=" + std::to_wstring(launchError) +
                L" startup=abort");
            return PresentMonRuntimeBootstrapResult::InstallFailed;
        case InstallerLaunch::TimedOut:
            Log(L"installer_wait=timeout action=leave-installer-running startup=abort");
            return PresentMonRuntimeBootstrapResult::InstallTimedOut;
        case InstallerLaunch::WaitFailed:
            Log(L"installer_wait=failed validation=failed startup=abort");
            return PresentMonRuntimeBootstrapResult::InstallFailed;
        case InstallerLaunch::Completed:
            break;
        }
        Log(L"installer_exit=" + std::to_wstring(exitCode));
        const auto classification = ClassifyPresentMonRuntimeMsiExit(exitCode);
        if (classification == PresentMonRuntimeMsiExit::Failed)
        {
            Log(L"validation=failed startup=abort");
            return PresentMonRuntimeBootstrapResult::InstallFailed;
        }
        if (classification == PresentMonRuntimeMsiExit::RebootRequiredCandidate)
        {
            Log(L"installer_exit=3010 startup=reboot-required");
            return PresentMonRuntimeBootstrapResult::InstalledRebootRequired;
        }
        PresentMonApi2ProbeResult probe{};
        PresentMonRuntimeReadinessEvidence installedEvidence{};
        const bool postInstallLiveReady =
            WaitForInstalledReadiness(probe, installedEvidence, false);
        if (ClassifyPostInstallReadiness(installedEvidence, postInstallLiveReady) !=
            PresentMonRuntimePostInstallReadiness::Installed)
        {
            if (probe.failure != PresentMonApi2ProbeFailure::None)
                LogProbeFailure(probe);
            Log(L"validation=failed startup=abort");
            return PresentMonRuntimeBootstrapResult::ValidationFailed;
        }
        Log(L"validation=ready");
        return PresentMonRuntimeBootstrapResult::Installed;
    }
    catch (...)
    {
        Log(L"validation=failed reason=exception");
        return PresentMonRuntimeBootstrapResult::InstallFailed;
    }
}
}
