#include "PresentMonApi2Client.h"

#include <fstream>
#include <iostream>

using namespace clawhud;

namespace
{
class ProbeClient final : public PresentMonApi2Client
{
public:
    bool Initialize() override { initialized = initializeResult; return initializeResult; }
    void Shutdown() noexcept override { ++shutdownCount; initialized = false; sessionOpen = false; }
    bool Initialized() const noexcept { return initialized; }
    DWORD LoaderError() const noexcept override { return loaderError; }
    const PresentMonApi2InitStatus& InitStatus() const noexcept override { return initStatus; }
    PM_STATUS OpenSession() override { sessionOpen = returnSession; return openStatus; }
    void CloseSession() noexcept override { sessionOpen = false; }
    bool SessionOpen() const noexcept override { return sessionOpen; }
    PM_STATUS GetIntrospectionRoot(const PM_INTROSPECTION_ROOT** root) override
    { *root = returnRoot ? &introspectionRoot : nullptr; return rootStatus; }
    PM_STATUS FreeIntrospectionRoot(const PM_INTROSPECTION_ROOT*) override
    { ++freeCount; return freeStatus; }

    bool initializeResult{ true };
    bool returnSession{ true };
    bool returnRoot{ true };
    PM_STATUS openStatus{ PM_STATUS_SUCCESS };
    PM_STATUS rootStatus{ PM_STATUS_SUCCESS };
    PM_STATUS freeStatus{ PM_STATUS_SUCCESS };
    DWORD loaderError{};
    PresentMonApi2InitStatus initStatus{};
    PM_INTROSPECTION_ROOT introspectionRoot{};
    int shutdownCount{};
    int freeCount{};

private:
    bool initialized{};
    bool sessionOpen{};
};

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
    ok &= Check(std::string(PresentMonApi2StatusName(
            PM_STATUS_MIDDLEWARE_SERVICE_MISMATCH)) == "MIDDLEWARE_SERVICE_MISMATCH",
        "API status diagnostics include symbolic service mismatch names");

    {
        ProbeClient probeClient;
        const auto result = ProbePresentMonApi2Session(probeClient);
        ok &= Check(result.failure == PresentMonApi2ProbeFailure::None &&
                result.sessionReturned && result.introspectionRootReturned &&
                probeClient.freeCount == 1 && probeClient.shutdownCount == 1,
            "successful live probe requires a non-null session and frees introspection before shutdown");
    }
    {
        ProbeClient probeClient;
        probeClient.openStatus = PM_STATUS_PIPE_ERROR;
        const auto result = ProbePresentMonApi2Session(probeClient);
        ok &= Check(result.failure == PresentMonApi2ProbeFailure::OpenSession &&
                result.openSessionStatus == PM_STATUS_PIPE_ERROR &&
                probeClient.shutdownCount == 1,
            "failed pmOpenSession status is preserved and the client is shut down");
    }
    {
        ProbeClient probeClient;
        probeClient.returnSession = false;
        const auto result = ProbePresentMonApi2Session(probeClient);
        ok &= Check(result.failure == PresentMonApi2ProbeFailure::NullSession &&
                result.openSessionStatus == PM_STATUS_SUCCESS &&
                !probeClient.freeCount && probeClient.shutdownCount == 1,
            "successful pmOpenSession with a null handle is rejected and cleaned up");
    }
    {
        ProbeClient probeClient;
        probeClient.rootStatus = PM_STATUS_SERVICE_ERROR;
        const auto result = ProbePresentMonApi2Session(probeClient);
        ok &= Check(result.failure == PresentMonApi2ProbeFailure::GetIntrospectionRoot &&
                result.introspectionStatus == PM_STATUS_SERVICE_ERROR &&
                probeClient.freeCount == 1 && probeClient.shutdownCount == 1,
            "introspection error is preserved and an unexpected returned root is freed");
    }
    {
        ProbeClient probeClient;
        probeClient.freeStatus = PM_STATUS_FAILURE;
        const auto result = ProbePresentMonApi2Session(probeClient);
        ok &= Check(result.failure == PresentMonApi2ProbeFailure::FreeIntrospectionRoot &&
                result.freeIntrospectionStatus == PM_STATUS_FAILURE &&
                probeClient.freeCount == 1 && probeClient.shutdownCount == 1,
            "introspection free failure prevents a ready result and still closes the session");
    }
    {
        ProbeClient probeClient;
        probeClient.initializeResult = false;
        probeClient.initStatus.failure = PresentMonApi2InitFailure::LoaderLoadFailed;
        probeClient.loaderError = ERROR_MOD_NOT_FOUND;
        const auto result = ProbePresentMonApi2Session(probeClient);
        ok &= Check(result.failure == PresentMonApi2ProbeFailure::Initialize &&
                result.initStatus.failure == PresentMonApi2InitFailure::LoaderLoadFailed &&
                result.initStatus.win32Error == ERROR_MOD_NOT_FOUND &&
                probeClient.shutdownCount == 1,
            "loader initialization failure preserves the Win32 error and cleans up");
    }

    const auto root = std::filesystem::temp_directory_path() /
        "ClawHUD-PresentMonApi2ClientTests";
    std::filesystem::remove_all(root);
    std::filesystem::create_directories(root / "app");
    const auto module = root / "app" / "ClawHUD.exe";
    const auto loader = root / "app" / "PresentMonAPI2Loader.dll";

    ok &= Check(PresentMonApi2AppLocalLoaderPath(module).empty(),
        "missing app-local loader is unavailable");
    std::ofstream(loader).put('x');
    ok &= Check(PresentMonApi2AppLocalLoaderPath(module) == loader,
        "app-local loader is selected");
    std::filesystem::create_directories(root / "Intel" / "PresentMon" / "SDK");
    const auto sdkLoader = root / "Intel" / "PresentMon" / "SDK" /
        "PresentMonAPI2Loader.dll";
    std::ofstream(sdkLoader).put('x');
    std::filesystem::remove(loader);
    ok &= Check(PresentMonApi2AppLocalLoaderPath(module).empty(),
        "SDK loader is never selected");

    PresentMonApi2Client client;
    ok &= Check(!client.Initialized() && !client.SessionOpen(),
        "new client starts uninitialized");
    client.Shutdown();
    client.Shutdown();
    ok &= Check(!client.Initialized() && !client.SessionOpen(),
        "repeated shutdown is safe");
    const bool initialized = client.Initialize();
    ok &= Check(initialized == client.Initialized(),
        "loader initialization state is internally consistent");
    if (!initialized)
    {
        ok &= Check(client.InitStatus().failure != PresentMonApi2InitFailure::None,
            "failed initialization preserves a failure reason");
        ok &= Check(std::string(PresentMonApi2InitFailureName(
            client.InitStatus().failure)) != "NONE",
            "failed initialization has a readable failure reason");
    }
    client.Shutdown();
    ok &= Check(!client.Initialized() && !client.SessionOpen(),
        "shutdown clears initialization after either initialization result");
    std::filesystem::remove_all(root);
    return ok ? 0 : 1;
}
