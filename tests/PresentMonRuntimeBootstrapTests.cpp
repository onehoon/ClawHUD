#include "PresentMonRuntimeBootstrap.h"

#include <iostream>

using namespace clawhud;

namespace
{
bool Check(bool condition, const char* message)
{
    if (condition) return true;
    std::cerr << "FAILED: " << message << '\n';
    return false;
}
}

int main()
{
    bool ok = true;
    const auto msi = PresentMonRuntimeMsiPathForModule(
        L"C:\\Apps\\ClawHUD\\ClawHUD.exe");
    ok &= Check(msi == L"C:\\Apps\\ClawHUD\\runtime\\ClawHUD.PresentMonRuntime.msi",
        "MSI path is resolved beside the executable");
    ok &= Check(PresentMonRuntimeMsiPathForModule({}).empty(),
        "empty module path returns no MSI path");

    // Evidence order: service running, registryPath, middlewareExists, nameValid,
    // compatible (ABI), versionFloorMet, service present, service start pending.
    const PresentMonRuntimeReadinessEvidence ready{
        true, true, true, true, true, true, true, false };
    ok &= Check(IsPresentMonRuntimeInstallationCompatible(ready) &&
        ClassifyPresentMonRuntimeReadiness(ready, true) ==
            PresentMonRuntimeReadinessAction::Ready,
        "healthy compatible in-floor runtime is ready after a live session probe");
    ok &= Check(!IsPresentMonRuntimeInstallationCompatible(
            { true, true, true, true, false, true }),
        "ABI-incompatible runtime is not ready");
    ok &= Check(!IsPresentMonRuntimeInstallationCompatible(
            { false, true, true, true, true, true }),
        "missing service is not ready");
    ok &= Check(!IsPresentMonRuntimeInstallationCompatible(
            { true, false, true, true, true, true }),
        "missing registry path is not ready");
    ok &= Check(!IsPresentMonRuntimeInstallationCompatible(
            { true, true, true, true, true, false }),
        "ABI-compatible but below the runtime version floor is not ready");
    ok &= Check(ClassifyPresentMonRuntimeReadiness(ready, false) ==
            PresentMonRuntimeReadinessAction::FailWithoutInstall,
        "live session failure on an installed compatible runtime does not reinstall it");
    const auto transientAction = ClassifyPresentMonRuntimeReadiness(ready, false,
        IsTransientPresentMonRuntimeProbeStatus(PM_STATUS_PIPE_ERROR));
    ok &= Check(transientAction == PresentMonRuntimeReadinessAction::WaitForReadiness &&
        ClassifyPresentMonRuntimeReadiness(ready, true) ==
            PresentMonRuntimeReadinessAction::Ready,
        "a transient pipe error retries and a later successful probe becomes ready");
    const bool mismatchIsTransient = IsTransientPresentMonRuntimeProbeStatus(
        PM_STATUS_MIDDLEWARE_SERVICE_MISMATCH);
    ok &= Check(!mismatchIsTransient &&
        ClassifyPresentMonRuntimeReadiness(ready, false, mismatchIsTransient) ==
            PresentMonRuntimeReadinessAction::FailWithoutInstall,
        "permanent service/middleware mismatch fails without retry or reinstall");
    const PresentMonRuntimeReadinessEvidence startPending{
        false, true, true, true, true, true, true, true };
    ok &= Check(ClassifyPresentMonRuntimeReadiness(startPending, false) ==
            PresentMonRuntimeReadinessAction::WaitForReadiness,
        "compatible installed runtime in SCM START_PENDING waits instead of launching MSI");
    ok &= Check(ClassifyPresentMonRuntimeReadiness(ready, true) ==
            PresentMonRuntimeReadinessAction::Ready,
        "healthy first live probe returns ready immediately without an MSI path");
    ok &= Check(ClassifyPostInstallReadiness(ready, true) ==
            PresentMonRuntimePostInstallReadiness::Installed,
        "post-install success requires compatible installed evidence and a live session");
    ok &= Check(ClassifyPostInstallReadiness(
            { true, true, true, true, true, false, true, false }, true) ==
            PresentMonRuntimePostInstallReadiness::ValidationFailed,
        "successful session cannot mask a post-install runtime below the version floor");
    ok &= Check(ClassifyPresentMonRuntimeReadiness(
            { true, true, true, true, true, false }, false) ==
            PresentMonRuntimeReadinessAction::Install,
        "runtime below the version floor uses the existing one-time MSI path");

    // Runtime version floor (Cleanup 3, work order 10.2). Separate from ABI.
    ok &= Check(!RuntimeVersionAtLeast({2,6,0}, {2,6,1}), "2.6.0 is below the 2.6.1 floor");
    ok &= Check(!RuntimeVersionAtLeast({2,5,1}, {2,6,1}), "2.5.1 is below the 2.6.1 floor");
    ok &= Check(!RuntimeVersionAtLeast({2,5,99}, {2,6,1}), "2.5.99 is below the 2.6.1 floor");
    ok &= Check(RuntimeVersionAtLeast({2,6,1}, {2,6,1}), "2.6.1 meets the 2.6.1 floor");
    ok &= Check(RuntimeVersionAtLeast({2,6,2}, {2,6,1}), "2.6.2 is above the 2.6.1 floor");
    ok &= Check(RuntimeVersionAtLeast({2,7,0}, {2,6,1}), "2.7.0 is above the 2.6.1 floor");
    ok &= Check(RuntimeVersionAtLeast({3,0,0}, {2,6,1}), "3.0.0 is above the 2.6.1 floor");
    {
        const auto required = RequiredPresentMonRuntimeVersion();
        ok &= Check(required.major == 2 && required.minor == 6 && required.patch == 1,
            "required runtime version tracks the CMake PRESENTMON_VERSION pin");
    }

    ok &= Check(ClassifyPresentMonRuntimeMsiExit(0) ==
        PresentMonRuntimeMsiExit::SuccessCandidate,
        "zero MSI exit is a success candidate");
    ok &= Check(ClassifyPresentMonRuntimeMsiExit(3010) ==
        PresentMonRuntimeMsiExit::RebootRequiredCandidate,
        "3010 MSI exit is a reboot-required candidate");
    ok &= Check(ClassifyPresentMonRuntimeMsiExit(1641) ==
        PresentMonRuntimeMsiExit::Failed,
        "unexpected reboot MSI exit is not accepted");
    ok &= Check(ClassifyPresentMonRuntimeMsiExit(1603) ==
        PresentMonRuntimeMsiExit::Failed,
        "other MSI failures are rejected");

    // Installer wait policy (Cleanup 2). The timeout path must classify as
    // TimedOut -> InstallTimedOut -> exit; RunInstaller closes only ClawHUD's
    // handle and never calls TerminateProcess on msiexec.
    ok &= Check(ClassifyInstallerWait(WAIT_OBJECT_0) ==
        InstallerWaitOutcome::Completed,
        "signalled installer wait is Completed");
    ok &= Check(ClassifyInstallerWait(WAIT_TIMEOUT) ==
        InstallerWaitOutcome::TimedOut,
        "expired installer wait is TimedOut, not Failed");
    ok &= Check(ClassifyInstallerWait(WAIT_FAILED) ==
        InstallerWaitOutcome::Failed,
        "failed installer wait is Failed");
    return ok ? 0 : 1;
}
