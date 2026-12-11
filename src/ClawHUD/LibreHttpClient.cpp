#include "LibreHttpClient.h"

#include <windows.h>
#include <winhttp.h>

#include <algorithm>
#include <array>
#include <string>

namespace clawhud
{
namespace
{
constexpr DWORD kTimeoutMs = 1000;
constexpr DWORD kMaximumBodyBytes = 4 * 1024 * 1024;

struct Handles
{
    HINTERNET session{};
    HINTERNET connection{};
    HINTERNET request{};
    ~Handles()
    {
        if (request) WinHttpCloseHandle(request);
        if (connection) WinHttpCloseHandle(connection);
        if (session) WinHttpCloseHandle(session);
    }
};

std::optional<std::string> GetBody()
{
    Handles h;
    h.session = WinHttpOpen(L"ClawHUD-LibreReader", WINHTTP_ACCESS_TYPE_NO_PROXY,
        WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!h.session || !WinHttpSetTimeouts(h.session, kTimeoutMs, kTimeoutMs, kTimeoutMs, kTimeoutMs))
        return std::nullopt;
    h.connection = WinHttpConnect(h.session, L"127.0.0.1", 8085, 0);
    if (!h.connection) return std::nullopt;
    h.request = WinHttpOpenRequest(h.connection, L"GET", L"/data.json", nullptr,
        WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, 0);
    if (!h.request) return std::nullopt;
    DWORD redirect = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
    if (!WinHttpSetOption(h.request, WINHTTP_OPTION_REDIRECT_POLICY, &redirect, sizeof(redirect)))
        return std::nullopt;
    if (!WinHttpSendRequest(h.request, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
            WINHTTP_NO_REQUEST_DATA, 0, 0, 0) || !WinHttpReceiveResponse(h.request, nullptr))
        return std::nullopt;
    DWORD status = 0, statusSize = sizeof(status);
    if (!WinHttpQueryHeaders(h.request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
            WINHTTP_HEADER_NAME_BY_INDEX, &status, &statusSize, WINHTTP_NO_HEADER_INDEX) || status != 200)
        return std::nullopt;

    std::string body;
    std::array<char, 16 * 1024> buffer{};
    for (;;)
    {
        DWORD available = 0;
        if (!WinHttpQueryDataAvailable(h.request, &available)) return std::nullopt;
        if (!available) break;
        if (available > kMaximumBodyBytes - body.size()) return std::nullopt;
        DWORD read = 0;
        const DWORD requested = (std::min)(static_cast<DWORD>(buffer.size()), available);
        if (!WinHttpReadData(h.request, buffer.data(), requested, &read)) return std::nullopt;
        if (!read || read > requested) return std::nullopt;
        body.append(buffer.data(), read);
    }
    return body;
}
}

std::optional<LibreTelemetrySnapshot> ReadLibreTelemetry(std::string* responseBody) noexcept
{
    return ReadLibreTelemetryWithBodyReader(&GetBody, responseBody);
}

std::optional<LibreTelemetrySnapshot> ReadLibreTelemetryWithBodyReader(
    LibreBodyReader reader, std::string* responseBody) noexcept
{
    try
    {
        if (!reader) return std::nullopt;
        const auto body = reader();
        if (!body) return std::nullopt;
        if (responseBody) *responseBody = *body;
        return ParseLibreTelemetryResponse(200, *body);
    }
    catch (...) { return std::nullopt; }
}
}
