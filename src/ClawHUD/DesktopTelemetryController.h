#pragma once

#include <windows.h>

#include <condition_variable>
#include <cstdint>
#include <functional>
#include <mutex>
#include <optional>
#include <thread>

#include "LibreSensorParser.h"

namespace clawhud
{
inline constexpr UINT kDesktopLibreTelemetryReadyMessage = WM_APP + 13;

class DesktopTelemetryController
{
public:
    using Reader = std::function<std::optional<LibreTelemetrySnapshot>()>;

    explicit DesktopTelemetryController(Reader reader = {});
    ~DesktopTelemetryController();
    DesktopTelemetryController(const DesktopTelemetryController&) = delete;
    DesktopTelemetryController& operator=(const DesktopTelemetryController&) = delete;

    void Bind(HWND messageWindow);
    void Start();
    void Stop() noexcept;
    std::optional<LibreTelemetrySnapshot> Snapshot() const;
    void AcknowledgeNotification() noexcept;
    bool Active() const noexcept;

private:
    void Run(std::uint64_t generation) noexcept;

    Reader reader_;
    HWND messageWindow_{};
    mutable std::mutex mutex_;
    std::condition_variable wake_;
    std::thread worker_;
    std::optional<LibreTelemetrySnapshot> latest_;
    std::uint64_t generation_{};
    bool active_{};
    bool notificationPending_{};
};
}
