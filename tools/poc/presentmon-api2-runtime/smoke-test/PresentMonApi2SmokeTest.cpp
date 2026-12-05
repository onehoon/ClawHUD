#include <Windows.h>

#include <cstdint>
#include <iostream>
#include <string_view>

struct PM_VERSION {
    std::uint16_t major;
    std::uint16_t minor;
    std::uint16_t patch;
    char tag[22];
    char hash[8];
    char config[4];
};

enum PM_STATUS : int {
    PM_STATUS_SUCCESS = 0,
};

using PM_SESSION_HANDLE = void*;
using PmGetApiVersion = PM_STATUS(__cdecl*)(PM_VERSION*);
using PmOpenSession = PM_STATUS(__cdecl*)(PM_SESSION_HANDLE*);
using PmCloseSession = PM_STATUS(__cdecl*)(PM_SESSION_HANDLE);
using PmGetIntrospectionRoot = PM_STATUS(__cdecl*)(PM_SESSION_HANDLE, const void**);
using PmFreeIntrospectionRoot = PM_STATUS(__cdecl*)(const void*);

int main(int argc, char** argv) {
    constexpr std::uint16_t expectedApiMajor = 3;
    constexpr std::uint16_t expectedApiMinor = 4;
    constexpr std::string_view expectedBuildHash = "95d0312";
    constexpr std::string_view expectedBuildConfig = "rel";
    const bool compatibleBuild = argc == 2 &&
        std::string_view(argv[1]) == "--compatible-build";
    if (argc != 1 && !compatibleBuild) {
        std::cerr << "Unexpected command-line argument\n";
        return 3;
    }
    HMODULE loader = LoadLibraryW(L"PresentMonAPI2Loader.dll");
    if (!loader) {
        std::cerr << "LoadLibraryW(PresentMonAPI2Loader.dll) failed: " << GetLastError() << '\n';
        return 1;
    }

    const auto getApiVersion = reinterpret_cast<PmGetApiVersion>(GetProcAddress(loader, "pmGetApiVersion"));
    const auto openSession = reinterpret_cast<PmOpenSession>(GetProcAddress(loader, "pmOpenSession"));
    const auto closeSession = reinterpret_cast<PmCloseSession>(GetProcAddress(loader, "pmCloseSession"));
    const auto getRoot = reinterpret_cast<PmGetIntrospectionRoot>(GetProcAddress(loader, "pmGetIntrospectionRoot"));
    const auto freeRoot = reinterpret_cast<PmFreeIntrospectionRoot>(GetProcAddress(loader, "pmFreeIntrospectionRoot"));
    if (!getApiVersion || !openSession || !closeSession || !getRoot || !freeRoot) {
        std::cerr << "Required loader export is missing\n";
        FreeLibrary(loader);
        return 2;
    }

    PM_VERSION version{};
    const PM_STATUS versionStatus = getApiVersion(&version);
    std::cout << "pmGetApiVersion status=" << static_cast<int>(versionStatus)
              << " version=" << version.major << '.' << version.minor << '.' << version.patch
              << " build=" << version.hash << " config=" << version.config << '\n';
    const bool apiVersionMatches = version.major == expectedApiMajor &&
        version.minor == expectedApiMinor;
    if (!apiVersionMatches) {
        std::cerr << "Expected PresentMon API " << expectedApiMajor << '.'
                  << expectedApiMinor << '\n';
    }
    const bool buildIdMatches = (compatibleBuild || version.hash == expectedBuildHash) &&
        version.config == expectedBuildConfig;
    if (!buildIdMatches) {
        std::cerr << "Expected Release build " << expectedBuildHash
                  << " (config " << expectedBuildConfig << ")\n";
    }

    PM_SESSION_HANDLE session = nullptr;
    const PM_STATUS openStatus = openSession(&session);
    std::cout << "pmOpenSession status=" << static_cast<int>(openStatus) << '\n';

    bool sessionClosed = false;
    bool introspectionReady = false;
    if (openStatus == PM_STATUS_SUCCESS && session) {
        const void* root = nullptr;
        const PM_STATUS rootStatus = getRoot(session, &root);
        std::cout << "pmGetIntrospectionRoot status=" << static_cast<int>(rootStatus)
                  << " root=" << (root ? "non-null" : "null") << '\n';
        if (root) {
            const PM_STATUS freeStatus = freeRoot(root);
            std::cout << "pmFreeIntrospectionRoot status=" << static_cast<int>(freeStatus) << '\n';
            introspectionReady = rootStatus == PM_STATUS_SUCCESS &&
                freeStatus == PM_STATUS_SUCCESS;
        }
        const PM_STATUS closeStatus = closeSession(session);
        std::cout << "pmCloseSession status=" << static_cast<int>(closeStatus) << '\n';
        sessionClosed = closeStatus == PM_STATUS_SUCCESS;
    } else {
        std::cout << "pmCloseSession status=NOT_CALLED\n";
    }

    FreeLibrary(loader);
    return versionStatus == PM_STATUS_SUCCESS && apiVersionMatches && buildIdMatches &&
        openStatus == PM_STATUS_SUCCESS && session != nullptr && introspectionReady &&
        sessionClosed ? 0 : 3;
}
