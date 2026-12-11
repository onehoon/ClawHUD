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
    Shutdown();
}

void DesktopTelemetryController::Bind(HWND messageWindow)
{
    std::lock_guard lock(mutex_);
    messageWindow_ = messageWindow;
}

void DesktopTelemetryController::Start()
{
    std::lock_guard lock(mutex_);
    if (shuttingDown_ || active_)
        return;
    latest_.reset();
    active_ = true;
    ++generation_;
    if (!worker_.joinable())
        worker_ = std::thread([this] { Run(); });
    wake_.notify_all();
}

void DesktopTelemetryController::Pause() noexcept
{
    {
        std::lock_guard lock(mutex_);
        active_ = false;
        ++generation_;
        latest_.reset();
    }
    wake_.notify_all();
}

void DesktopTelemetryController::Shutdown() noexcept
{
    Pause();
    {
        std::lock_guard lock(mutex_);
        shuttingDown_ = true;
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

void DesktopTelemetryController::Run() noexcept
{
    std::optional<bool> lastAvailable;
    for (;;)
    {
        std::unique_lock lock(mutex_);
        wake_.wait(lock, [this] { return active_ || shuttingDown_; });
        if (shuttingDown_)
            return;
        const auto generation = generation_;
        lock.unlock();

        std::optional<LibreTelemetrySnapshot> value;
        try { value = reader_(); }
        catch (...) { value.reset(); }

        HWND window{};
        bool changedState{};
        lock.lock();
        if (shuttingDown_)
            return;
        if (!active_ || generation_ != generation)
            continue;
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
        lock.unlock();
        if (changedState)
            RuntimeLogger::Log(RuntimeLogLevel::Info, *lastAvailable
                ? L"[DesktopLibre] connected" : L"[DesktopLibre] unavailable");

        lock.lock();
        wake_.wait_for(lock, std::chrono::seconds(1), [this, generation]
            { return shuttingDown_ || !active_ || generation_ != generation; });
    }
}
}
