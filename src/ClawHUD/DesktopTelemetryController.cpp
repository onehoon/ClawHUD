#include "DesktopTelemetryController.h"

#include "LibreHttpClient.h"
#include "RuntimeLogger.h"

#include <chrono>
#include <utility>

namespace clawhud
{
namespace
{
std::optional<LibreTelemetrySnapshot> Read()
{
    return ReadLibreTelemetry();
}
}

DesktopTelemetryController::DesktopTelemetryController(Reader reader)
    : reader_(reader ? std::move(reader) : Reader{Read})
{
}

DesktopTelemetryController::~DesktopTelemetryController()
{
    Stop();
}

void DesktopTelemetryController::Bind(HWND messageWindow)
{
    std::lock_guard lock(mutex_);
    messageWindow_ = messageWindow;
}

void DesktopTelemetryController::Start()
{
    if (Active())
        return;
    Stop();
    std::uint64_t generation;
    {
        std::lock_guard lock(mutex_);
        latest_.reset();
        notificationPending_ = false;
        active_ = true;
        generation = ++generation_;
    }
    worker_ = std::thread([this, generation] { Run(generation); });
}

void DesktopTelemetryController::Stop() noexcept
{
    {
        std::lock_guard lock(mutex_);
        if (!active_ && !worker_.joinable())
            return;
        active_ = false;
        ++generation_;
        latest_.reset();
        notificationPending_ = false;
    }
    wake_.notify_all();
    if (worker_.joinable())
        worker_.join();
}

std::optional<LibreTelemetrySnapshot> DesktopTelemetryController::Snapshot() const
{
    std::lock_guard lock(mutex_);
    return latest_;
}

void DesktopTelemetryController::AcknowledgeNotification() noexcept
{
    std::lock_guard lock(mutex_);
    notificationPending_ = false;
}

bool DesktopTelemetryController::Active() const noexcept
{
    std::lock_guard lock(mutex_);
    return active_;
}

void DesktopTelemetryController::Run(std::uint64_t generation) noexcept
{
    std::optional<bool> lastAvailable;
    for (;;)
    {
        std::optional<LibreTelemetrySnapshot> value;
        try { value = reader_(); }
        catch (...) { value.reset(); }

        HWND window{};
        bool changedState{};
        {
            std::lock_guard lock(mutex_);
            if (!active_ || generation_ != generation)
                return;
            changedState = !lastAvailable || static_cast<bool>(value) != *lastAvailable;
            lastAvailable = static_cast<bool>(value);
            latest_ = std::move(value);
            window = messageWindow_;
            if (window && !notificationPending_)
            {
                notificationPending_ = true;
                if (!PostMessageW(window, kDesktopLibreTelemetryReadyMessage, 0, 0))
                    notificationPending_ = false;
            }
        }
        if (changedState)
            RuntimeLogger::Log(RuntimeLogLevel::Info, *lastAvailable
                ? L"[DesktopLibre] connected" : L"[DesktopLibre] unavailable");

        std::unique_lock lock(mutex_);
        if (wake_.wait_for(lock, std::chrono::seconds(1), [this, generation]
            { return !active_ || generation_ != generation; }))
            return;
    }
}
}
